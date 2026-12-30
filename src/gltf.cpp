#include "vulkan-renderer/render_context.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/hash_map.hpp"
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

using yacsl::containers::HashMap;
using yacsl::containers::Option, yacsl::containers::Result;
using yacsl::containers::Vector, yacsl::containers::Vector32;
using yacsl::debug::log_error, yacsl::debug::log_trace1;
using yacsl::math::Mat4, yacsl::f32, yacsl::f64, yacsl::u32, yacsl::u8;
using yacsl::memory::MainArenaAllocator;
using yacsl::utils::NIL, yacsl::utils::Nil;
using Object     = yacsl::json::Object<MainArenaAllocator, u32>;
using Array      = yacsl::json::Array<MainArenaAllocator, u32>;
using Value      = yacsl::json::Value<MainArenaAllocator, u32>;
using JSONString = yacsl::json::String<MainArenaAllocator, u32>;
using Error      = RenderContext::LoadGLTFError;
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
    log_error("Could not find JSON value {}[{?}]", #obj, key);                 \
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

#define PROPAGATE(res)                                                         \
  if ((res).is_error()) [[unlikely]] {                                         \
    return (res).error_unchecked();                                            \
  }

namespace {
struct Accessor {
  VertexAttributeType data_type;
  u32                 offset;
  u32                 count;
  u32                 stride;
};
struct Primitive {
  u32                 first_index   = 0;
  u32                 index_count   = 0;
  u32                 vertex_offset = 0;
  VertexDesc          vertex_desc;
  VkPrimitiveTopology topology   = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkIndexType         index_type = VK_INDEX_TYPE_MAX_ENUM;
};
struct DrawCallDesc {
  Material::Description material_desc;
  VkIndexType           index_type = VK_INDEX_TYPE_MAX_ENUM;

  constexpr bool operator==(this DrawCallDesc const&,
                            DrawCallDesc const&) = default;
};
struct DrawCall {
  Scene::DrawCall                        scene_call;
  Vector32<VkDrawIndexedIndirectCommand> indirect_cmds;
};
struct Hash {
  using SizeT = yacsl::usize;
  SizeT operator()(this Hash const& /*self*/,
                   DrawCallDesc const& desc) noexcept {
    return static_cast<u32>(desc.index_type) ^
           static_cast<u32>(desc.material_desc.topology) * 123 ^
           desc.material_desc.vertex_desc.stride;
  }
};
using Mesh = Vector32<Primitive>;
struct State {
  RenderContext*        ctx         = nullptr;
  yacsl::memory::Arena* other_arena = nullptr;

  Object                         root;
  yacsl::ranges::Slice<u8 const> bin_buffer;

  Vector32<Accessor> accessors;

  Vector32<Option<Mesh>> meshes;
  Vector32<u8>           indices;
  Vector32<u8>           vertices;

  HashMap<DrawCallDesc, DrawCall, 0, MainArenaAllocator, Hash> draw_calls;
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

  log_trace1("The JSON: {}", state->root);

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

  state->bin_buffer = {read.bytes().data(), chunk_length};

  return NIL;
}

static Result<Nil, Error> validate_buffers(State* state) noexcept {
  OBJ_GET(Array, buffers, state->root, "buffers");

  if (buffers.len() > 1) {
    log_error("There must be exactly one buffer pointing to the binary chunk. "
              "URIs to external files are not supported.");
    return UnsupportedContents;
  }
  VAL_GET(Object, buffer, buffers[0]);
  if (buffer.contains("uri")) {
    log_error("There must be exactly one buffer pointing to the binary chunk. "
              "URIs to external files are not supported.");
    return UnsupportedContents;
  }
  OBJ_GET(f64, buffer_len, buffer, "byteLength");
  if (static_cast<u32>(buffer_len) != state->bin_buffer.len()) {
    log_error("The size of the buffer ({}) doesn't match that of the binary "
              "chunk ({}).",
              buffer_len, state->bin_buffer.len());
    return UnsupportedContents;
  }

  return NIL;
}

static Result<VertexAttributeType, Error>
get_type(yacsl::ranges::GenericStringView<char, u32> type, u32 component_type) {
  using enum VertexAttributeType;
  using yacsl::operator""_u32;

  u32 gl_float          = 0x1406;
  u32 gl_unsigned_short = 0x1403;
  if (component_type == gl_float) {
    if (type == "VEC2") {
      return VertexAttributeType::F32x2;
    }
    if (type == "VEC3") {
      return VertexAttributeType::F32x3;
    }
    log_error("Only VEC2 and VEC3 are supported for GL_FLOAT, not {}", type);
    return UnsupportedContents;
  }
  if (component_type == gl_unsigned_short) {
    if (type == "SCALAR") {
      return VertexAttributeType::U16x2;
    }
    log_error("Only SCALAR is supported for GL_UNSIGNED_SHORT, not {}", type);
    return UnsupportedContents;
  }
  log_error("Component type {} ({#x}) is unsupported!", component_type,
            component_type);
  return UnsupportedContents;
}

static Result<Nil, Error> parse_accessors(State* state) noexcept {
  OBJ_GET(Array, accessors, state->root, "accessors");
  OBJ_GET(Array, buffer_views, state->root, "bufferViews");

  state->accessors.resize(accessors.len());

  for (auto const i : accessors.indices()) {
    auto& accessor = state->accessors[i];

    VAL_GET(Object, json_accessor, accessors[i]);

    OBJ_GET(f64, component_type, json_accessor, "componentType");
    OBJ_GET(JSONString, type, json_accessor, "type");

    auto type_res = get_type(type.view(), static_cast<u32>(component_type));
    PROPAGATE(type_res);
    accessor.data_type = type_res.value_unchecked();

    OBJ_GET(f64, count, json_accessor, "count");
    accessor.count = static_cast<u32>(count);

    OBJ_GET(f64, view_index, json_accessor, "bufferView");
    if (view_index > buffer_views.len()) {
      log_error(
          "accessor {} points buffer view {} which doesn't exist (there are "
          "only {})",
          i, view_index, buffer_views.len());
      return InvalidContents;
    }

    ARR_GET(Object, view, buffer_views, static_cast<u32>(view_index));

    auto stride_opt = view.get_option("stride");
    if (stride_opt.is_value()) {
      VAL_GET(f64, stride, stride_opt.value_unchecked());
      accessor.stride = static_cast<u32>(stride);
    } else {
      accessor.stride = size_of_type(accessor.data_type);
    }

    OBJ_GET(f64, view_offset, view, "byteOffset");
    accessor.offset = static_cast<u32>(view_offset);

    auto offset_opt = json_accessor.get_option("byteOffset");
    if (offset_opt.is_value()) {
      VAL_GET(f64, offset, offset_opt.value_unchecked());
      accessor.offset += static_cast<u32>(offset);
    }

    log_trace1(
        "accessors[{}]: data_type = {}, offset = {}, count = {}, stride = {}",
        i, accessor.data_type, accessor.offset, accessor.count,
        accessor.stride);
  }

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

static void store_accessor_data(State const& state, u8* data, u32 stride,
                                Accessor accessor) {
  log_trace1("src accessor: stride = {}, type = {}, count = {}, offset = {}",
             accessor.stride, accessor.data_type, accessor.count,
             accessor.offset);
  log_trace1("dst address: {}, dst stride: {}", static_cast<void const*>(data),
             stride);

  u8 const* base = state.bin_buffer.data() + accessor.offset;
  for (u32 i = 0; i < accessor.count; ++i) {
    yacsl::memory::copy({base + yacsl::usize{i} * accessor.stride,
                         size_of_type(accessor.data_type)},
                        data + yacsl::usize{i} * stride);
  }
}

static Result<VertexAttributeUsage, Error>
vertex_attrib_usage(JSONString const& name) noexcept {
  using enum VertexAttributeUsage;
  if (name == "POSITION") {
    return Position;
  }
  if (name == "NORMAL") {
    return Normal;
  }
  if (name == "TEXCOORD_0") {
    return TexCoord0;
  }
  log_error("Invalid or unsupported vertex attribute {}!", name);
  return UnsupportedContents;
}

static Result<VkPrimitiveTopology, Error>
get_topology(Object const& primitive) {
  auto mode_opt = primitive.get_option("mode");
  if (mode_opt.is_nil()) {
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  }
  VAL_GET(f64, mode, mode_opt.value_unchecked());
  if (mode == 0) {
    return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
  }
  if (mode == 1) {
    return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
  }
  if (mode == 4) {
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  }
  log_error("Invalid topology {}! It must be GL_POINTS, GL_LINES or "
            "GL_TRIANGLES.",
            mode);
  return InvalidContents;
}

static Result<Nil, Error> store_indices(State* state, Primitive* primitive,
                                        Object const& json_primitive) noexcept {
  OBJ_GET(f64, indices_accessor_idx, json_primitive, "indices");
  if (indices_accessor_idx < 0 ||
      indices_accessor_idx > state->accessors.len()) {
    log_error("accessor {} does not exist (there are {})", indices_accessor_idx,
              state->accessors.len());
    return InvalidContents;
  }

  auto const& indices_accessor =
      state->accessors[static_cast<u32>(indices_accessor_idx)];
  if (indices_accessor.data_type == VertexAttributeType::U16x2) {
    primitive->index_type = VK_INDEX_TYPE_UINT16;
  } else {
    primitive->index_type = VK_INDEX_TYPE_UINT32;
  }

  auto grown = state->indices.grow(indices_accessor.count *
                                   size_of_type(indices_accessor.data_type));

  store_accessor_data(*state, grown.data(),
                      size_of_type(indices_accessor.data_type),
                      indices_accessor);

  return NIL;
}

static Result<Nil, Error> store_vertices(State* state, Primitive* primitive,
                                         Object const& json_primitive) {
  OBJ_GET(Object, attributes, json_primitive, "attributes");

  Vector32<u32> accessor_indices;
  accessor_indices.reserve(attributes.pair_count());

  Option<u32> vertex_count = NIL;

  for (auto const& [attrib_name, accessor_idx_val] : attributes) {
    VAL_GET(f64, accessor_idx, accessor_idx_val);
    accessor_indices.push(static_cast<u32>(accessor_idx));

    auto const& accessor = state->accessors[static_cast<u32>(accessor_idx)];

    auto usage_res = vertex_attrib_usage(attrib_name);
    PROPAGATE(usage_res);
    auto type = accessor.data_type;

    primitive->vertex_desc.attributes.push(VertexAttribute{
        .type   = type,
        .usage  = usage_res.value_unchecked(),
        .offset = primitive->vertex_desc.stride,
    });
    primitive->vertex_desc.stride += size_of_type(type);

    if (vertex_count.is_nil()) {
      vertex_count = accessor.count;
    } else if (vertex_count != accessor.count) {
      log_error("All vertex attribute accessors must have the same count! "
                "Got {} and {}.",
                vertex_count, accessor.count);
      return InvalidContents;
    }
  }

  u8* base = state->vertices
                 .grow(primitive->vertex_desc.stride * vertex_count.value_or(0))
                 .data();
  for (auto const idx_idx : accessor_indices.indices()) {
    store_accessor_data(*state, base, primitive->vertex_desc.stride,
                        state->accessors[accessor_indices[idx_idx]]);
    base += size_of_type(primitive->vertex_desc.attributes[idx_idx].type);
  }

  return NIL;
}

static Result<Nil, Error> create_mesh(State* state, f64 mesh_index) noexcept {
  if (state->meshes[static_cast<u32>(mesh_index)].is_value()) {
    return NIL;
  }

  OBJ_GET(Array, json_meshes, state->root, "meshes");
  ARR_GET(Object, json_mesh, json_meshes, static_cast<u32>(mesh_index));
  OBJ_GET(Array, json_primitives, json_mesh, "primitives");

  auto& mesh = state->meshes[static_cast<u32>(mesh_index)].emplace();
  mesh.resize(json_primitives.len());

  for (auto const i : json_primitives.indices()) {
    VAL_GET(Object, json_primitive, json_primitives[i]);

    auto& primitive = mesh[i];

    auto topology_res = get_topology(json_primitive);
    PROPAGATE(topology_res);
    primitive.topology = topology_res.value_unchecked();

    auto indices_res = store_indices(state, &primitive, json_primitive);
    PROPAGATE(indices_res);

    auto vertices_res = store_vertices(state, &primitive, json_primitive);
    PROPAGATE(vertices_res);
  }

  return NIL;
}

static void create_draw_call(State* state, Primitive const& primitive) {
  DrawCallDesc call_desc = {
      .material_desc =
          {
              .vertex_desc     = primitive.vertex_desc,
              .vertex_shader   = nullptr,
              .fragment_shader = nullptr,
              .bind_groups     = {},
              .topology        = primitive.topology,
          },
      .index_type = primitive.index_type,
  };
  VkDrawIndexedIndirectCommand indirect_cmd = {
      .indexCount    = primitive.index_count,
      .instanceCount = 1,
      .firstIndex    = primitive.first_index,
      .vertexOffset  = static_cast<yacsl::i32>(primitive.vertex_offset),
      .firstInstance = 0,
  };
  DrawCall draw_call = {
      .scene_call =
          {
              .material            = nullptr,
              .index_type          = primitive.index_type,
              .indirect_draw_range = {0, 1},
          },
      .indirect_cmds = {indirect_cmd},
  };
  auto inserted_res = state->draw_calls.try_insert(call_desc, draw_call);

  if (inserted_res.is_value()) {
    auto swapper = yacsl::memory::ArenaSwapper(*state->other_arena);

    auto& inserted               = inserted_res.value_unchecked();
    inserted.scene_call.material = static_cast<Material*>(
        MainArenaAllocator::INSTANCE
            .allocate({.size = sizeof(Material), .align = alignof(Material)})
            .data);
    yacsl::memory::construct_at(inserted.scene_call.material,
                                call_desc.material_desc);
  } else {
    auto& existing = inserted_res.error_unchecked();
    existing.indirect_cmds.push(indirect_cmd);
    existing.scene_call.indirect_draw_range = {
        0,
        existing.scene_call.indirect_draw_range.end() + 1,
    };
  }
}

static Result<Nil, Error> parse_node(State* state, f64 index,
                                     Mat4<f32> parent_transform) {
  log_trace1("Parsing node #{}...", index);

  OBJ_GET(Array, nodes, state->root, "nodes");

  ARR_GET(Object, node_obj, nodes, static_cast<u32>(index));

  auto transform_res = get_transform(node_obj);
  PROPAGATE(transform_res);
  auto transform = transform_res.value_unchecked() * parent_transform;

  auto mesh_index_opt = node_obj.get_option("mesh");
  if (mesh_index_opt.is_value()) {
    VAL_GET(f64, mesh_index, mesh_index_opt.value_unchecked());
    auto mesh_res = create_mesh(state, mesh_index);
    PROPAGATE(mesh_res);

    for (auto const& primitive :
         state->meshes[static_cast<u32>(mesh_index)].value_unchecked()) {
      create_draw_call(state, primitive);
    }
  }

  auto children_opt = node_obj.get_option("children");
  if (children_opt.is_value()) {
    VAL_GET(Array, children, children_opt.value_unchecked());

    for (auto const& child : children) {
      VAL_GET(f64, node_index, child);
      auto node_res = parse_node(state, node_index, transform);
      PROPAGATE(node_res);
    }
  }
  return NIL;
} // namespace vulkan_renderer

static Scene create_scene(State* state) noexcept {
  Scene                                  scene;
  Vector32<VkDrawIndexedIndirectCommand> all_cmds;

  for (auto const& [desc, call] : state->draw_calls) {
    scene._draw_calls.push({
        .material   = call.scene_call.material,
        .index_type = call.scene_call.index_type,
        .indirect_draw_range =
            {
                call.scene_call.indirect_draw_range.begin() + all_cmds.len(),
                call.scene_call.indirect_draw_range.end() + all_cmds.len(),
            },
    });
    all_cmds.push_range(call.indirect_cmds);
  }

  scene._vertex_buffer =
      GPUBuffer({state->vertices.bytes().data(), state->vertices.bytes().len()},
                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  scene._index_buffer =
      GPUBuffer({state->indices.bytes().data(), state->indices.bytes().len()},
                VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
  scene._indirect_buffer =
      GPUBuffer({all_cmds.bytes().data(), all_cmds.bytes().len()},
                VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);

  return scene;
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
    return FileOpenFailed;
  }

  State state = {
      .ctx         = &self,
      .other_arena = &arena,
  };

  auto read       = file.value_unchecked().read_chars();
  auto header_res = parse_header(&state, read.view());
  if (header_res.is_error()) [[unlikely]] {
    swap(arena, MainArenaAllocator::INSTANCE);
    return header_res.error_unchecked();
  }

  auto buffer_res = validate_buffers(&state);
  PROPAGATE(buffer_res);

  auto accessor_res = parse_accessors(&state);
  PROPAGATE(accessor_res);

  OBJ_GET(Array, json_scenes, state.root, "scenes");
  Vector<Scene> scenes;

  for (auto const& scene_value : json_scenes) {
    VAL_GET(Object, scene_obj, scene_value);
    OBJ_GET(Array, scene_nodes, scene_obj, "nodes");

    OBJ_GET(Array, meshes, state.root, "meshes");
    state.meshes = Vector32<Option<Mesh>>(meshes.len(), NIL);

    for (auto const& node : scene_nodes) {
      VAL_GET(f64, node_idx, node);
      auto node_res =
          parse_node(&state, node_idx, yacsl::math::identity<f32>());
      PROPAGATE(node_res);
    }

    Scene scene = create_scene(&state);
    {
      auto swapper = yacsl::memory::ArenaSwapper(arena);
      scenes.push(yacsl::memory::move(scene));
    }
  }

  swap(arena, MainArenaAllocator::INSTANCE);

  return scenes;
}

} // namespace vulkan_renderer
