// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#pragma once

#include <array>
#include <cstdint>

#include "common/vector_math.h"

/**
 * Freecam: a game-agnostic free camera for the hardware renderers (OpenGL / Vulkan).
 *
 * The PICA200 has no fixed-function transform stage: every game computes clip-space
 * positions inside its own vertex shader, so there is no "view matrix" the emulator can
 * grab. Instead the freecam works on the final clip-space position of every vertex:
 *
 *   1. Un-project the clip-space position back to an approximate view space of the game's
 *      own camera, assuming a symmetric perspective projection with a user-adjustable
 *      vertical field of view.
 *   2. Apply the free camera transform (position + yaw/pitch/roll) in that space.
 *   3. Re-project with the same projection.
 *
 * Draws using an orthographic projection (w == 1, i.e. HUD/2D elements) are left untouched,
 * or optionally hidden.
 */
namespace VideoCore::Freecam {

enum class Input : std::size_t {
    Forward,
    Back,
    Left,
    Right,
    Up,
    Down,
    YawLeft,
    YawRight,
    PitchUp,
    PitchDown,
    RollLeft,
    RollRight,
    Fast,
    Slow,
    FovIncrease,
    FovDecrease,
    Count,
};

/// Data uploaded to the vertex shader uniform block.
struct ShaderData {
    /// Rows of the 3x4 view transform applied in the reconstructed view space.
    std::array<Common::Vec4f, 3> rows;
    /// x: enabled (1/0), y: tan(vfov/2), z: tan(hfov/2), w: flags (bit0 depth mode, bit1 hide HUD)
    Common::Vec4f params;
};

void SetEnabled(bool enabled);
bool IsEnabled();

void SetHideHud(bool hide);
bool IsHudHidden();

/// Alternate depth reconstruction for games whose projection maps the far plane to -1.
void SetAltDepth(bool alt);
bool IsAltDepth();

void SetInvertVertical(bool invert);
bool IsInvertVertical();
void SetInvertHorizontal(bool invert);
bool IsInvertHorizontal();

/// Moves the camera back to the game's own camera.
void Reset();

void SetInput(Input input, bool pressed);
void ReleaseAllInputs();

/// Mouse look, in pixels of mouse movement.
void AddMouseLook(float dx, float dy);

/// Multiplies the movement speed by 1.25^steps.
void AdjustSpeed(int steps);
float GetSpeed();
float GetFov();

/// Integrates held inputs. Call regularly from the frontend while enabled.
void Tick(float delta_seconds);

/// Monotonic counter that changes whenever the shader data could have changed.
std::uint64_t GetVersion();

/// Builds the shader data for a viewport with the given width/height ratio in screen space
/// (horizontal / vertical, e.g. 400/240 for the top screen).
ShaderData GetShaderData(float screen_aspect);

} // namespace VideoCore::Freecam
