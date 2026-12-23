"""Coordinate system conversion from Unreal Engine to Drag[en]gine.

Both are left handed. Unreal has X forward, Y right, Z up in centimeters. Drag[en]gine has X right,
Y up, Z forward in meters. Mapping (x, y, z) -> (y, z, x) is a cyclic permutation so it keeps the
handedness and triangle winding. Rotation conventions of Drag[en]gine matrices (decMatrix) are
replicated here so euler angles written to files match what the engine reads back.
"""

import math
from typing import Sequence, Tuple

Vec3 = Tuple[float, float, float]
Matrix3 = Tuple[Vec3, Vec3, Vec3]

CM_TO_M = 0.01
IDENTITY: Matrix3 = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))

# rows give the Drag[en]gine axis from the Unreal axis: x = ue.y, y = ue.z, z = ue.x
_P: Matrix3 = ((0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0))


def position(x: float, y: float, z: float) -> Vec3:
    """Unreal position in centimeters to Drag[en]gine position in meters."""
    return (y * CM_TO_M, z * CM_TO_M, x * CM_TO_M)


def direction(x: float, y: float, z: float) -> Vec3:
    """Unreal direction or unit-less vector to Drag[en]gine."""
    return (y, z, x)


def length(value: float) -> float:
    return value * CM_TO_M


def mat_mul(a: Matrix3, b: Matrix3) -> Matrix3:
    return tuple(tuple(sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)) for i in range(3))


def transpose(m: Matrix3) -> Matrix3:
    return tuple(tuple(m[j][i] for j in range(3)) for i in range(3))


def mat_vec(m: Matrix3, v: Sequence[float]) -> Vec3:
    return tuple(sum(m[i][k] * v[k] for k in range(3)) for i in range(3))


def rotator_to_quaternion(pitch: float, yaw: float, roll: float) -> Tuple[float, float, float, float]:
    """FRotator (degrees) to quaternion (x, y, z, w), same formula as FRotator::Quaternion."""
    half = math.pi / 360.0
    sp, cp = math.sin(pitch * half), math.cos(pitch * half)
    sy, cy = math.sin(yaw * half), math.cos(yaw * half)
    sr, cr = math.sin(roll * half), math.cos(roll * half)
    return (
        cr * sp * sy - sr * cp * cy,
        -cr * sp * cy - sr * cp * sy,
        cr * cp * sy - sr * sp * cy,
        cr * cp * cy + sr * sp * sy,
    )


def quaternion_to_matrix(x: float, y: float, z: float, w: float) -> Matrix3:
    """Rotation matrix acting on column vectors."""
    n = math.sqrt(x * x + y * y + z * z + w * w)
    if n == 0.0:
        return IDENTITY
    x, y, z, w = x / n, y / n, z / n, w / n
    return (
        (1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
        (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
        (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)),
    )


def basis_to_matrix(x_axis: Vec3, y_axis: Vec3, z_axis: Vec3) -> Matrix3:
    """Matrix with the given axes as columns."""
    return tuple(tuple(axis[i] for axis in (x_axis, y_axis, z_axis)) for i in range(3))


def cross(a: Vec3, b: Vec3) -> Vec3:
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def normalized(v: Vec3) -> Vec3:
    n = math.sqrt(sum(c * c for c in v))
    return (v[0] / n, v[1] / n, v[2] / n) if n > 1e-12 else v


def orthonormal_basis(x_axis: Vec3, y_axis: Vec3) -> Matrix3:
    """Right angled frame from a primary and secondary axis, X from the first, Z their cross product."""
    x_axis = normalized(x_axis)
    z_axis = normalized(cross(x_axis, y_axis))
    y_axis = cross(z_axis, x_axis)
    return basis_to_matrix(x_axis, y_axis, z_axis)


def rotation_to_de(m: Matrix3) -> Matrix3:
    """Unreal rotation matrix (acting on column vectors) to the equivalent Drag[en]gine matrix."""
    return mat_mul(mat_mul(_P, m), transpose(_P))


def rebase_to_rest(
    rest_rotation: Matrix3, rest_position: Vec3, pose_rotation: Matrix3, pose_position: Vec3
) -> Tuple[Matrix3, Vec3]:
    """Delta of an absolute bone pose relative to the rig rest pose.

    Drag[en]gine applies a keyframe as a delta on top of the rig bone rest transform, so the final
    local transform is rest(delta(p)). Solving for the delta gives delta = rest^-1 * pose.
    """
    inverse = transpose(rest_rotation)
    diff = tuple(pose_position[i] - rest_position[i] for i in range(3))
    return mat_mul(inverse, pose_rotation), mat_vec(inverse, diff)


def matrix_from_euler(rx: float, ry: float, rz: float) -> Matrix3:
    """Drag[en]gine decMatrix::SetRotation for euler angles in radians."""
    a, b = math.sin(rx), math.cos(rx)
    c, d = math.sin(ry), math.cos(ry)
    e, f = math.sin(rz), math.cos(rz)
    g, h, i, j = d * f, c * f, c * e, d * e
    return (
        (g - a * i, a * h + j, -c * b),
        (-b * e, b * f, a),
        (h + a * j, -a * g + i, b * d),
    )


def euler_from_matrix(m: Matrix3) -> Vec3:
    """Euler angles in degrees, same as decMatrix::GetEulerAngles."""
    a23 = m[1][2]
    if a23 < 1.0:
        if a23 > -1.0:
            angles = (math.asin(a23), math.atan2(-m[0][2], m[2][2]), math.atan2(-m[1][0], m[1][1]))
        else:
            angles = (-math.pi * 0.5, 0.0, -math.atan2(m[2][0], m[0][0]))
    else:
        angles = (math.pi * 0.5, 0.0, math.atan2(m[2][0], m[0][0]))
    return tuple(math.degrees(v) for v in angles)


def quaternion_to_de_euler(x: float, y: float, z: float, w: float) -> Vec3:
    return euler_from_matrix(rotation_to_de(quaternion_to_matrix(x, y, z, w)))


def rotator_to_de_euler(pitch: float, yaw: float, roll: float) -> Vec3:
    return quaternion_to_de_euler(*rotator_to_quaternion(pitch, yaw, roll))


# flips local X and Z: the light shines along its local +Z, the sun lies in the opposite direction
_TOWARD_SUN: Matrix3 = ((-1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, -1.0))


def directional_light_orientation(pitch: float, yaw: float, roll: float) -> Vec3:
    """Euler degrees of a sun layer for an Unreal directional light rotator.

    The sun layer takes the direction toward the sun as its local +Z. Unreal lights shine along their forward
    axis, so the toward-sun frame is the light frame turned by 180 degrees around Y.
    """
    light = rotation_to_de(quaternion_to_matrix(*rotator_to_quaternion(pitch, yaw, roll)))
    return euler_from_matrix(mat_mul(light, _TOWARD_SUN))
