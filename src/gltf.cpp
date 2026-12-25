#include "vulkan-renderer/render_context.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/option.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/json/json.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/math/transformations.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/utils/nil.hpp"

namespace vulkan_renderer {

using yacsl::containers::Option, yacsl::containers::Result;
using yacsl::containers::Vector, yacsl::containers::Vector32;
using yacsl::math::Mat4, yacsl::f32, yacsl::f64, yacsl::u32, yacsl::u8;
using yacsl::memory::MainArenaAllocator, yacsl::debug::log_error;
using yacsl::utils::NIL, yacsl::utils::Nil;
using Object = yacsl::json::Object<MainArenaAllocator, u32>;
using Array  = yacsl::json::Array<MainArenaAllocator, u32>;
using Value  = yacsl::json::Value<MainArenaAllocator, u32>;
using Error  = RenderContext::LoadGLTFError;
using enum Error;

#define VAL_GET(type, var, val)                                                \
  if (!(val).data.is_a<type>()) [[unlikely]] {                                 \
    log_error("JSON value not of type {}", #type);                             \
    return InvalidContents;                                                    \
  } /*NOLINTNEXTLINE(bugprone-macro-parentheses)*/                             \
  type const& var = (val).data.get_unchecked<type>();

#define OBJ_GET(type, var, obj, key)                                           \
  auto _##var##_opt_var = (obj).get_option(key);                               \
  if (_##var##_opt_var.is_nil()) [[unlikely]] {                                \
    log_error("Could not find JSON value {}[{}]", #obj, key);                  \
    return InvalidContents;                                                    \
  }                                                                            \
  if (!_##var##_opt_var.value_unchecked().data.is_a<type>()) [[unlikely]] {    \
    log_error("JSON value {}[{}] was not of type {}", #obj, key, #type);       \
    return InvalidContents;                                                    \
  } /*NOLINTNEXTLINE(bugprone-macro-parentheses)*/                             \
  type const& var =                                                            \
      _##var##_opt_var.value_unchecked().data.get_unchecked<type>();

#define ARR_GET(type, var, arr, index)                                         \
  if ((arr).len() < (index)) [[unlikely]] {                                    \
    log_error("Could not find JSON value {}[{}]", #arr, index);                \
    return InvalidContents;                                                    \
  }                                                                            \
  if (!(arr)[index].data.is_a<type>()) [[unlikely]] {                          \
    log_error("JSON value {}[{}] was not of type {}", #arr, index, #type);     \
    return InvalidContents;                                                    \
  } /*NOLINTNEXTLINE(bugprone-macro-parentheses)*/                             \
  type const& var = arr[index].data.get_unchecked<type>();

namespace {
struct Mesh {
  u32        first_index   = 0;
  u32        index_count   = 0;
  u32        vertex_offset = 0;
  VertexDesc vertex_desc;
};
struct State {
  RenderContext* ctx = nullptr;

  Object                         root;
  yacsl::ranges::Slice<u8 const> bin_buffer;

  Vector32<Option<Mesh>> meshes;
  Vector32<u8>           indices;
  Vector32<u8>           vertices;
};
} // namespace

static Result<Nil, Error>
parse_header(State* state, yacsl::ranges::StringView read) noexcept {
  if (read.len() > yacsl::meta::Limits<u32>::MAX) {
    return FileTooLarge;
  }
  if (read.len() < sizeof(u32) * 5) {
    log_error("GLB files are at least 20 bytes because of the header and JSON "
              "chunk header, but only {} bytes were provided: {?}",
              read.len(), read);
    return FileTruncated;
  }
  if (!read.remove_prefix("glTF")) {
    return InvalidHeader;
  }

  auto get_u32 = [&] {
    return u32{read.remove_first()} | u32{read.remove_first()} << 8 |
           u32{read.remove_first()} << 16 | u32{read.remove_first()} << 24;
  };

  u32 version = get_u32();
  if (version != 2) {
    log_error("Only glTF 2.0 is supported, got {}", version);
    return UnsupportedVersion;
  }
  u32 length = get_u32();
  if (length > read.len() + sizeof(u32) * 3) {
    log_error("The header indicated a {}-byte file, but there are only {}!",
              length, read.len());
    return FileTruncated;
  }
  if (length < read.len() + sizeof(u32) * 3) {
    log_error("The header indicated a {}-byte file, but there are {}!", length,
              read.len() + sizeof(u32) * 3);
    return FileTooLarge;
  }

  u32 chunk_length = get_u32();
  if (chunk_length > read.len()) {
    log_error("The JSON chunk indicates it has a length of {}, but only {} "
              "bytes are remaining",
              chunk_length, read.len());
    return FileTruncated;
  }

  if (!read.remove_prefix("JSON")) {
    log_error("The first chunk must be of type JSON, not {?}", read.first_n(4));
    return InvalidHeader;
  }

  auto parsed =
      yacsl::json::parse<MainArenaAllocator, u32>({read.data(), chunk_length});
  read.remove_prefix(chunk_length);

  if (parsed.is_error()) {
    log_error("Invalid JSON: {}", parsed.error_unchecked());
    return InvalidJSON;
  }
  VAL_GET(Object, root, parsed.value_unchecked());
  state->root = yacsl::memory::move(root);

  if (read.len() == 0) {
    return NIL;
  }

  if (read.len() < sizeof(u32) * 2) {
    log_error("There are {} trailing bytes after the JSON chunk!", read.len());
    return FileTruncated;
  }

  chunk_length = get_u32();
  if (!read.remove_prefix("BIN\0")) {
    log_error("The second chunk must be of type BIN, not {?}", read.first_n(4));
  }

  if (chunk_length > read.len()) {
    log_error("The BIN chunk indicates it has a length of {}, but only {} "
              "bytes are remaining.",
              chunk_length, read.len());
    return FileTruncated;
  }

  state->bin_buffer = read.bytes();

  return NIL;
}

static Result<Mat4<f32>, Error> get_transform(Object const& node) {
  auto translation_opt = node.get_option("translation");

  auto transform = yacsl::math::identity<f32>();

  if (translation_opt.is_value()) {
    VAL_GET(Array, translation, translation_opt.value_unchecked());
    if (translation.len() != 3) {
      log_error("node[\"translation\"] must be a number[3]!");
      return InvalidContents;
    }
    VAL_GET(f64, x, translation[0]);
    VAL_GET(f64, y, translation[1]);
    VAL_GET(f64, z, translation[2]);

    transform = yacsl::math::translate<f32>({
        static_cast<f32>(x),
        static_cast<f32>(y),
        static_cast<f32>(z),
    });
  }

  return transform;
}

static Result<Nil, Error> create_mesh(State* state, f64 index) noexcept {
  if (state->meshes[static_cast<u32>(index)].is_value()) {
    return NIL;
  }

  return NIL;
}

static Result<Nil, Error> parse_node(State* state, f64 index,
                                     Mat4<f32> parent_transform) {
  yacsl::debug::log_trace1("Parsing node #{}...", index);

  OBJ_GET(Array, nodes, state->root, "nodes");

  ARR_GET(Object, node_obj, nodes, static_cast<u32>(index));

  auto transform_res = get_transform(node_obj);
  if (transform_res.is_error()) [[unlikely]] {
    return transform_res.error_unchecked();
  }
  auto transform = transform_res.value_unchecked() * parent_transform;

  auto mesh_index_opt = node_obj.get_option("mesh");
  if (mesh_index_opt.is_value()) {
    VAL_GET(f64, mesh_index, mesh_index_opt.value_unchecked());
    auto res = create_mesh(state, mesh_index);
    if (res.is_error()) [[unlikely]] {
      return res.error_unchecked();
    }
  }

  auto children_opt = node_obj.get_option("children");
  if (children_opt.is_value()) {
    VAL_GET(Array, children, children_opt.value_unchecked());

    for (auto const& child : children) {
      VAL_GET(f64, node_index, child);
      parse_node(state, node_index, transform);
    }
  }
  return NIL;
}

Result<Vector<Scene>, Error>
RenderContext::load_gltf(this RenderContext&    self,
                         yacsl::fs::Path const& path) noexcept {
  if (path.extension() != "glb") [[unlikely]] {
    return NotGLB;
  }

  // Just Arena::Scope(MainArenaAllocator::INSTANCE) would reset the scenes
  // vector.
  auto arena       = yacsl::memory::Arena(1 * yacsl::utils::MiB);
  auto arena_scope = yacsl::memory::Arena::Scope(arena);

  swap(arena, MainArenaAllocator::INSTANCE);

  auto file = yacsl::fs::File::open(path, yacsl::fs::OpenFlags::Read);
  if (file.is_error()) [[unlikely]] {
    swap(arena, MainArenaAllocator::INSTANCE);
    arena.reset();
    return FileOpenFailed;
  }

  State state = {.ctx = &self};

  auto read   = file.value_unchecked().read_chars();
  auto parsed = parse_header(&state, read.view());
  if (parsed.is_error()) [[unlikely]] {
    arena.reset();
    swap(arena, MainArenaAllocator::INSTANCE);
    return parsed.error_unchecked();
  }

  OBJ_GET(Array, json_scenes, state.root, "scenes");
  Vector<Scene> scenes;

  for (auto const& scene : json_scenes) {
    VAL_GET(Object, scene_obj, scene);
    OBJ_GET(Array, scene_nodes, scene_obj, "nodes");

    OBJ_GET(Array, meshes, state.root, "meshes");
    state.meshes = Vector32<Option<Mesh>>(meshes.len(), NIL);

    for (auto const& node : scene_nodes) {
      VAL_GET(f64, node_idx, node);
      auto loaded = parse_node(&state, node_idx, yacsl::math::identity<f32>());
    }
  }

  swap(arena, MainArenaAllocator::INSTANCE);

  return scenes;
}

} // namespace vulkan_renderer
