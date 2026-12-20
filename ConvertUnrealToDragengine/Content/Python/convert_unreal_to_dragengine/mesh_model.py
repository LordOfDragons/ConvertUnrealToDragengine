"""Mesh data in Drag[en]gine space and the writer of the binary .demodel format (version 6).

The format is described by deModelModule.cpp of the model module. Normals and tangents are not stored,
the engine calculates them. What is stored per triangle corner are group indices: corners of the same
vertex sharing a normal (or tangent) index are smoothed together.
"""

import struct
from dataclasses import dataclass, field, replace
from typing import Dict, List, Optional, Sequence, Tuple

from .coords import Vec3

SIGNATURE = b"Drag[en]gine Model"
VERSION = 6
FLAG_LARGE_MODEL = 0x2
LARGE_THRESHOLD = 65000
TEXTURE_SIZE = 1024
MAX_NAME_LENGTH = 255
_NORMAL_PRECISION = 1000  # normals closer than this share a smoothing group
_MIN_WEIGHT = 0.001


@dataclass
class BoneData:
    name: str
    parent: int = -1
    position: Vec3 = (0.0, 0.0, 0.0)
    euler: Vec3 = (0.0, 0.0, 0.0)  # degrees


@dataclass
class MeshData:
    positions: List[Vec3] = field(default_factory=list)
    triangles: List[Tuple[int, int, int]] = field(default_factory=list)
    triangle_materials: List[int] = field(default_factory=list)
    # unit normal of each triangle corner, None to smooth all triangles around a vertex
    corner_normals: Optional[List[Tuple[Vec3, Vec3, Vec3]]] = None
    # index into uvs of each triangle corner, None if the mesh has no texture coordinates
    corner_uvs: Optional[List[Tuple[int, int, int]]] = None
    uvs: List[Tuple[float, float]] = field(default_factory=list)
    texture_names: List[str] = field(default_factory=list)
    bones: List[BoneData] = field(default_factory=list)
    # bone index and weight pairs of each vertex, None if the mesh is not skinned
    weights: Optional[List[List[Tuple[int, float]]]] = None
    warnings: List[str] = field(default_factory=list)


def _string8(text: str) -> bytes:
    data = text.encode("utf-8")[:MAX_NAME_LENGTH]
    return struct.pack("<B", len(data)) + data


def _unique_names(names: Sequence[str]) -> List[str]:
    seen: Dict[str, int] = {}
    result = []
    for name in names:
        name = name or "material"
        if name in seen:
            seen[name] += 1
            name = f"{name}_{seen[name]}"
        seen[name] = seen.get(name, 0)
        result.append(name)
    return result


def _weight_sets(mesh: MeshData, bone_count: int) -> Tuple[List[List[Tuple[int, int]]], List[int]]:
    """Distinct weight sets (bone, weight in 1/1000) and for each vertex the 1 based set index, 0 for none."""
    sets: List[List[Tuple[int, int]]] = []
    lookup: Dict[Tuple[Tuple[int, int], ...], int] = {}
    vertex_sets: List[int] = []

    for vertex_weights in mesh.weights or [[] for _ in mesh.positions]:
        merged: Dict[int, float] = {}
        for bone, weight in vertex_weights:
            if 0 <= bone < bone_count and weight >= _MIN_WEIGHT:
                merged[bone] = merged.get(bone, 0.0) + weight
        total = sum(merged.values())
        if total <= 0.0:
            vertex_sets.append(0)
            continue

        entries = tuple(sorted((bone, max(1, int(round(w / total * 1000.0)))) for bone, w in merged.items()))[:255]
        if entries not in lookup:
            lookup[entries] = len(sets)
            sets.append(list(entries))
        vertex_sets.append(lookup[entries] + 1)
    return sets, vertex_sets


def _quantized(normal: Vec3) -> Tuple[int, int, int]:
    return tuple(int(round(c * _NORMAL_PRECISION)) for c in normal)


def _reverse_winding(mesh: MeshData) -> MeshData:
    """Reverses the corner order of every face, corner normals and uvs follow the triangle corners."""
    return replace(
        mesh,
        triangles=[(a, c, b) for a, b, c in mesh.triangles],
        corner_normals=None if mesh.corner_normals is None else [(n[0], n[2], n[1]) for n in mesh.corner_normals],
        corner_uvs=None if mesh.corner_uvs is None else [(u[0], u[2], u[1]) for u in mesh.corner_uvs])


def build_demodel(levels: Sequence[MeshData]) -> bytes:
    """Model with one entry per level of detail, the first level is the base mesh.

    Bones and texture names are shared by all levels and taken from the base level.
    """
    base = levels[0]
    texture_names = _unique_names(base.texture_names or ["material"])

    out = bytearray(SIGNATURE)
    out += struct.pack("<HHHHHHH", VERSION, 0, len(base.bones), len(texture_names), 1, 0, len(levels))

    for bone in base.bones:
        out += _string8(bone.name)
        out += struct.pack("<3f", *bone.position)
        out += struct.pack("<3f", *bone.euler)
        out += struct.pack("<H", bone.parent + 1)

    for name in texture_names:
        out += _string8(name)
        out += struct.pack("<HHH", TEXTURE_SIZE, TEXTURE_SIZE, 0)

    out += _string8("")  # the one texture coordinate set

    for level in levels:
        # Unreal front faces are wound opposite to Drag[en]gine front faces
        out += _encode_level(_reverse_winding(level), len(base.bones), len(texture_names))
    return bytes(out)


def _encode_level(mesh: MeshData, bone_count: int, texture_count: int) -> bytes:
    vertex_count = len(mesh.positions)
    face_count = len(mesh.triangles)
    sets, vertex_sets = _weight_sets(mesh, bone_count)

    # smoothing groups of normals and tangents
    normal_groups: Dict[Tuple, int] = {}
    tangent_groups: Dict[Tuple, int] = {}
    corner_normal_indices: List[Tuple[int, int, int]] = []
    corner_tangent_indices: List[Tuple[int, int, int]] = []
    uvs = mesh.uvs if mesh.corner_uvs is not None and mesh.uvs else [(0.0, 0.0)]

    for face, triangle in enumerate(mesh.triangles):
        normals, tangents = [], []
        for corner, vertex in enumerate(triangle):
            normal_key = (vertex,) + (_quantized(mesh.corner_normals[face][corner])
                                      if mesh.corner_normals is not None else ())
            normals.append(normal_groups.setdefault(normal_key, len(normal_groups)))
            uv_index = mesh.corner_uvs[face][corner] if mesh.corner_uvs is not None else 0
            tangents.append(tangent_groups.setdefault((vertex, uv_index), len(tangent_groups)))
        corner_normal_indices.append(tuple(normals))
        corner_tangent_indices.append(tuple(tangents))

    # the index size is decided per level, the engine reads the large flag of each level
    large = max(len(normal_groups), len(tangent_groups), len(sets), vertex_count, face_count,
                len(uvs)) > LARGE_THRESHOLD
    index_format = "<i" if large else "<H"

    def index(value: int) -> bytes:
        return struct.pack(index_format, value)

    # lod error flag stays unset, the engine then estimates the error itself
    out = bytearray(struct.pack("<B", FLAG_LARGE_MODEL if large else 0))
    for count in (len(normal_groups), len(tangent_groups), len(sets), vertex_count, face_count, 0):
        out += index(count)

    for weight_set in sets:
        out += struct.pack("<B", len(weight_set))
        for bone, weight in weight_set:
            out += struct.pack("<HH", bone, weight)

    for vertex, position in enumerate(mesh.positions):
        out += index(vertex_sets[vertex])
        out += struct.pack("<3f", *position)

    out += index(len(uvs))
    for u, v in uvs:
        out += struct.pack("<2f", u, v)

    max_texture = texture_count - 1
    for face, triangle in enumerate(mesh.triangles):
        material = mesh.triangle_materials[face] if face < len(mesh.triangle_materials) else 0
        out += struct.pack("<H", min(max(material, 0), max_texture))
        for group in (triangle, corner_normal_indices[face], corner_tangent_indices[face],
                      mesh.corner_uvs[face] if mesh.corner_uvs is not None else (0, 0, 0)):
            for value in group:
                out += index(value)
    return bytes(out)
