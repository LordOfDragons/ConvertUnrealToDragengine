"""Reads Unreal static and skeletal meshes and physics assets using the Geometry Script plugin.

Geometry Script gives access to the editable mesh (shared vertices, per corner normals and uvs, bone
hierarchy and skin weights) which the render data does not. Return values of Unreal functions with
output parameters arrive as tuples with the return value first, see _results().
"""

import re
import tempfile
from pathlib import Path
from typing import Any, Callable, List, Optional, Tuple

import unreal

from . import coords
from .mesh_model import BoneData, MeshData

_EMPTY_WARNING = "Mesh has no triangles, skipped."


def _results(value: Any) -> tuple:
    return value if isinstance(value, tuple) else (value,)


def _function(library: Any, *names: str) -> Callable:
    """First existing function of the candidate names.

    Python names of functions containing acronyms such as IDs differ between versions (get_..._ids or
    get_..._i_ds), so names also match with underscores ignored.
    """
    for name in names:
        function = getattr(library, name, None)
        if function is not None:
            return function

    wanted = {name.replace("_", "") for name in names}
    for attribute in dir(library):
        if attribute.replace("_", "") in wanted:
            return getattr(library, attribute)
    raise AttributeError(f"{library} has none of {names}")


def _new_dynamic_mesh():
    try:
        return unreal.DynamicMesh()
    except Exception:
        return unreal.new_object(unreal.DynamicMesh)


def _read_lod(lod_index: int = 0):
    # the editable mesh only holds the base level, higher levels exist in the render data
    lod_type = (unreal.GeometryScriptLODType.MAX_AVAILABLE if lod_index == 0
                else unreal.GeometryScriptLODType.RENDER_DATA)
    return unreal.GeometryScriptMeshReadLOD(lod_type=lod_type, lod_index=lod_index)


def _copy_options():
    return unreal.GeometryScriptCopyMeshFromAssetOptions(
        apply_build_settings=True, request_tangents=True, ignore_remove_degenerates=True, use_build_scale=True)


def _asset_package(asset) -> str:
    return asset.get_path_name().split(".")[0]


def _lod_count(asset) -> int:
    """Number of levels of detail of a static or skeletal mesh, the base mesh alone if unknown."""
    for name in ("get_num_lods", "get_lod_num"):
        getter = getattr(asset, name, None)
        if getter is not None:
            try:
                return max(1, int(getter()))
            except Exception:
                pass
    return 1


class MeshReader:
    """Converts mesh assets to MeshData, the physics asset text export is cached in a temporary directory."""

    def __init__(self):
        self._dir = tempfile.TemporaryDirectory(prefix="ConvertUnrealToDragengine_")
        self._assets = unreal.GeometryScript_AssetUtils
        self._queries = unreal.GeometryScript_MeshQueries
        self._lists = unreal.GeometryScript_List
        self._uvs = unreal.GeometryScript_UVs
        self._bones = unreal.GeometryScript_BoneWeights

    def close(self) -> None:
        self._dir.cleanup()

    # static meshes

    def _read_levels(self, asset, read_level: Callable[[int], MeshData]) -> List[MeshData]:
        """Base level followed by the non empty levels of detail. A level that cannot be read ends the list."""
        base = read_level(0)
        levels = [base]
        for lod in range(1, _lod_count(asset)):
            try:
                level = read_level(lod)
            except Exception as err:
                base.warnings.append(f"LOD {lod} could not be read, it and following LODs are skipped: {err}")
                break
            if not level.triangles:
                continue
            base.warnings.extend(f"LOD {lod}: {message}" for message in level.warnings)
            levels.append(level)
        return levels

    def read_static(self, package: str) -> Optional[List[MeshData]]:
        """MeshData of each level of detail, the base level first."""
        asset = unreal.EditorAssetLibrary.load_asset(package)
        if not isinstance(asset, unreal.StaticMesh):
            return None

        materials, slot_names = _results(self._assets.get_material_list_from_static_mesh(asset))[:2]
        names = [str(n) for n in slot_names]

        def read_level(lod: int) -> MeshData:
            mesh = _new_dynamic_mesh()
            options = _copy_options()
            try:
                _results(self._assets.copy_mesh_from_static_mesh_v2(asset, mesh, options, _read_lod(lod), False))
            except AttributeError:
                _results(self._assets.copy_mesh_from_static_mesh(asset, mesh, options, _read_lod(lod)))
            data = MeshData(texture_names=names)
            self._read_geometry(mesh, data)
            return data

        return self._read_levels(asset, read_level)

    # skeletal meshes

    def read_skeletal(self, package: str) -> Optional[Tuple[List[MeshData], Any]]:
        """MeshData of each level of detail and the physics asset of the mesh if it has one."""
        asset = unreal.EditorAssetLibrary.load_asset(package)
        if not isinstance(asset, unreal.SkeletalMesh):
            return None

        materials, slot_names = _results(self._assets.get_material_list_from_skeletal_mesh(asset))[:2]
        names = [str(n) for n in slot_names]
        # bones of the base level, all levels of detail are skinned to the same skeleton
        bones: List[BoneData] = []
        warnings: List[str] = []

        def read_level(lod: int) -> MeshData:
            mesh = _new_dynamic_mesh()
            _results(self._assets.copy_mesh_from_skeletal_mesh(asset, mesh, _copy_options(), _read_lod(lod)))
            if lod == 0:
                bones.extend(self._read_skeleton(asset, mesh))
                if not bones:
                    warnings.append("Skeleton bones are not available, the model is not skinned.")
            data = MeshData(texture_names=names, bones=bones)
            self._read_geometry(mesh, data)
            if bones:
                data.weights = self._read_weights(mesh, len(data.positions))
            return data

        levels = self._read_levels(asset, read_level)
        levels[0].warnings.extend(warnings)
        return levels, _physics_asset(asset)

    def _read_skeleton(self, asset, mesh) -> List[BoneData]:
        bones = self._read_bones(mesh)
        if not bones:
            # the source model may carry no bones, the render data always does
            skeleton = asset.get_editor_property("skeleton")
            if skeleton is not None:
                _results(_function(self._bones, "copy_bones_from_skeleton")(skeleton, mesh))
                bones = self._read_bones(mesh)
        return bones


    def _read_bones(self, mesh) -> List[BoneData]:
        infos = _results(_function(self._bones, "get_all_bones_info")(mesh))
        infos = sorted(infos[-1] if len(infos) > 1 else [], key=lambda info: int(info.index))
        bones = []
        for info in infos:
            local = info.local_transform
            t, q = local.translation, local.rotation
            bones.append(BoneData(
                str(info.name), int(info.parent_index), coords.position(t.x, t.y, t.z),
                coords.quaternion_to_de_euler(q.x, q.y, q.z, q.w)))
        return bones

    def _read_weights(self, mesh, vertex_count: int) -> List[List[Tuple[int, float]]]:
        get_weights = _function(self._bones, "get_vertex_bone_weights")
        weights = []
        for vertex in range(vertex_count):
            result = _results(get_weights(mesh, vertex))
            weights.append([(int(w.bone_index), float(w.weight)) for w in result[1]] if len(result) > 1 else [])
        return weights

    # geometry

    def _read_geometry(self, mesh, data: MeshData) -> None:
        try:
            _results(_function(unreal.GeometryScript_MeshRepair, "compact_mesh")(mesh))
        except Exception as err:
            data.warnings.append(f"Mesh could not be compacted: {err}")

        positions = _function(self._lists, "convert_vector_list_to_array")(
            _results(_function(self._queries, "get_all_vertex_positions")(mesh, False))[1])
        triangles = _function(self._lists, "convert_triangle_list_to_array")(
            _results(_function(self._queries, "get_all_triangle_indices")(mesh, False))[1])
        data.positions = [coords.position(p.x, p.y, p.z) for p in positions]
        data.triangles = [(int(t.x), int(t.y), int(t.z)) for t in triangles]
        if not data.triangles:
            data.warnings.append(_EMPTY_WARNING)
            return

        material_ids = _function(unreal.GeometryScript_Materials, "get_all_triangle_material_ids")(mesh)
        material_ids = _results(material_ids)
        if len(material_ids) > 2 and material_ids[2]:
            data.triangle_materials = [int(i) for i in _function(
                self._lists, "convert_index_list_to_array")(material_ids[1])]
        else:
            data.triangle_materials = [0] * len(data.triangles)

        self._read_corner_attributes(mesh, data)

    def _read_corner_attributes(self, mesh, data: MeshData) -> None:
        get_normals = _function(self._queries, "get_triangle_normal_tangents")
        get_elements = _function(self._uvs, "get_mesh_triangle_uv_element_ids")
        get_uv = _function(self._uvs, "get_mesh_uv_element_position")

        normals, corner_uvs, uv_lookup, uvs = [], [], {}, []
        has_normals = has_uvs = True
        for triangle in range(len(data.triangles)):
            if has_normals:
                result = _results(get_normals(mesh, triangle))
                if len(result) > 2 and result[1]:
                    n = result[2]
                    normals.append(tuple(coords.normalized(coords.direction(v.x, v.y, v.z))
                                         for v in (n.vector0, n.vector1, n.vector2)))
                else:
                    has_normals = False
            if has_uvs:
                result = _results(get_elements(mesh, 0, triangle))
                if len(result) > 2 and result[2]:
                    elements = []
                    for element in (result[1].x, result[1].y, result[1].z):
                        if element not in uv_lookup:
                            position = _results(get_uv(mesh, 0, element))[1]
                            uv_lookup[element] = len(uvs)
                            uvs.append((float(position.x), float(position.y)))
                        elements.append(uv_lookup[element])
                    corner_uvs.append(tuple(elements))
                else:
                    has_uvs = False

        data.corner_normals = normals if has_normals else None
        data.corner_uvs, data.uvs = (corner_uvs, uvs) if has_uvs else (None, [])
        if not has_normals:
            data.warnings.append("Mesh has no normals, all faces are smoothed.")
        if not has_uvs:
            data.warnings.append("Mesh has no texture coordinates.")

    # physics asset

    def physics_asset_text(self, physics_asset) -> Optional[str]:
        """Text export of the physics asset, which unlike its python properties contains all bodies and constraints."""
        name = re.sub(r"[^A-Za-z0-9_]", "_", _asset_package(physics_asset))
        path = Path(self._dir.name) / f"{name}.t3d"

        task = unreal.AssetExportTask()
        task.set_editor_property("object", physics_asset)
        task.set_editor_property("filename", str(path))
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        try:
            if unreal.Exporter.run_asset_export_task(task) and path.exists():
                return path.read_text(encoding="utf-8", errors="replace")
        except Exception:
            pass
        return None


def _physics_asset(skeletal_mesh):
    try:
        return skeletal_mesh.get_editor_property("physics_asset")
    except Exception:
        return None
