#include "vulkan-renderer/render_context.hpp"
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

using yacsl::containers::Vector, yacsl::containers::Result;
using yacsl::math::Mat4, yacsl::f32, yacsl::f64, yacsl::u32;
using yacsl::memory::MainArenaAllocator, yacsl::debug::log_error;
using yacsl::utils::NIL, yacsl::utils::Nil;
using Object = yacsl::json::Object<MainArenaAllocator, u32>;
using Array  = yacsl::json::Array<MainArenaAllocator, u32>;
using Value  = yacsl::json::Value<MainArenaAllocator, u32>;
using Error  = RenderContext::LoadGLTFError;
using enum Error;

#define VAL_GETP(var, val, type)                                               \
  do {                                                                         \
    auto&& _val = val;                                                         \
    if (!_val.data.is_a<type>()) [[unlikely]] {                                \
      log_error("JSON value was not of type {}", #type);                       \
      return InvalidContents;                                                  \
    }                                                                          \
    auto& _var = var;                                                          \
    _var       = &_val.data.get_unchecked<type>();                             \
  } while (false)

#define OBJ_GETP(var, obj, type, key)                                          \
  do {                                                                         \
    auto _opt = (obj).get_option(key);                                         \
    if (_opt.is_nil() || !_opt.value_unchecked().data.is_a<type>())            \
        [[unlikely]] {                                                         \
      log_error("Could not find JSON entry at key {}", key);                   \
      return InvalidContents;                                                  \
    }                                                                          \
    auto& _var = var;                                                          \
    _var       = &_opt.value_unchecked().data.get_unchecked<type>();           \
  } while (false)

#define ARR_GETP(var, arr, type, index)                                        \
  do {                                                                         \
    if ((arr).len() < (index) || !(arr)[index].data.is_a<type>())              \
        [[unlikely]] {                                                         \
      log_error("JSON array doesn't have a {}th element!", index);             \
      return InvalidContents;                                                  \
    }                                                                          \
    auto& _var = var;                                                          \
    _var       = &(arr)[index].data.get_unchecked<type>();                     \
  } while (false)

namespace {
struct State {
  RenderContext* ctx = nullptr;

  Object const* root   = nullptr;
  Array const*  scenes = nullptr;
  Array const*  nodes  = nullptr;
  Array const*  meshes = nullptr;
};
} // namespace

static Result<Value, Error>
parse_header(yacsl::ranges::StringView read) noexcept {
  if (read.len() > yacsl::meta::Limits<u32>::MAX) {
    return FileTooLarge;
  }
  if (read.len() < sizeof(u32) * 5) {
    return FileTruncated;
  }
  if (read.first_n(4) != "glTF") {
    return InvalidHeader;
  }
  u32 version = u32{read[4]} | u32{read[5]} << 8 | u32{read[6]} << 16 |
                u32{read[7]} << 24;
  if (version != 2) {
    return UnsupportedVersion;
  }
  u32 length = u32{read[8]} | u32{read[9]} << 8 | u32{read[10]} << 16 |
               u32{read[11]} << 24;
  if (length > read.len()) {
    return FileTruncated;
  }
  if (length < read.len()) {
    return FileTooLarge;
  }

  u32 chunk_length = u32{read[12]} | u32{read[13]} << 8 | u32{read[14]} << 16 |
                     u32{read[15]} << 24;
  if (chunk_length > read.len() - sizeof(u32) * 5) {
    return FileTruncated;
  }

  if (read.subview(16, 4) != "JSON") {
    return InvalidHeader;
  }

  auto parsed = yacsl::json::parse<MainArenaAllocator, u32>(
      {read.data() + 20, chunk_length});
  if (parsed.is_error()) {
    return InvalidJSON;
  }

  return parsed.value_unchecked();
}

static Result<Mat4<f32>, Error> get_transform(Object const& node) {
  auto translation_opt = node.get_option("translation");

  auto transform = yacsl::math::identity<f32>();

  if (translation_opt.is_value()) {
    Array const* translation = nullptr;
    VAL_GETP(translation, translation_opt.value_unchecked(), Array);
    if (translation->len() != 3) {
      log_error("node[\"translation\"] must be a number[3]!");
      return InvalidContents;
    }
    f64 const* x = nullptr;
    f64 const* y = nullptr;
    f64 const* z = nullptr;
    VAL_GETP(x, (*translation)[0], f64);
    VAL_GETP(y, (*translation)[1], f64);
    VAL_GETP(z, (*translation)[2], f64);

    transform = yacsl::math::translate<f32>({
        static_cast<f32>(*x),
        static_cast<f32>(*y),
        static_cast<f32>(*z),
    });
  }

  return transform;
}

static Result<Nil, Error> parse_node(State* state, f64 index,
                                     Mat4<f32> parent_transform) {
  yacsl::debug::log_trace1("Parsing node #{}...", index);
  Object const* node_obj = nullptr;
  ARR_GETP(node_obj, *state->nodes, Object, static_cast<u32>(index));

  auto transform_res = get_transform(*node_obj);
  if (transform_res.is_error()) [[unlikely]] {
    return transform_res.error_unchecked();
  }
  auto transform = transform_res.value_unchecked() * parent_transform;

  auto children_opt = node_obj->get_option("children");
  if (children_opt.is_value()) {
    Array const* children = nullptr;
    VAL_GETP(children, children_opt.value_unchecked(), Array);

    for (auto const& child : *children) {
      f64 const* pnode_index = nullptr;
      VAL_GETP(pnode_index, child, f64);
      parse_node(state, index, transform);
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

  auto read   = file.value_unchecked().read_chars();
  auto parsed = parse_header(read.view());
  if (parsed.is_error()) {
    arena.reset();
    swap(arena, MainArenaAllocator::INSTANCE);
    return InvalidJSON;
  }

  State state = {.ctx = &self};

  VAL_GETP(state.root, parsed.value_unchecked(), Object);
  OBJ_GETP(state.nodes, *state.root, Array, "nodes");
  OBJ_GETP(state.meshes, *state.root, Array, "meshes");
  OBJ_GETP(state.scenes, *state.root, Array, "scenes");

  Vector<Scene> scenes;

  for (auto const& scene : *state.scenes) {
    Object const* scene_obj = nullptr;
    VAL_GETP(scene_obj, scene, Object);
    Array const* scene_nodes = nullptr;
    OBJ_GETP(scene_nodes, *scene_obj, Array, "nodes");

    for (auto const& node : *scene_nodes) {
      f64 const* node_idx = nullptr;
      VAL_GETP(node_idx, node, f64);
      auto loaded = parse_node(&state, *node_idx, yacsl::math::identity<f32>());
    }
  }

  swap(arena, MainArenaAllocator::INSTANCE);

  return scenes;
}

} // namespace vulkan_renderer
