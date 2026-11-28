// Copyright 2026 Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

#include "common/common_types.h"
#include "video_core/freecam.h"

namespace VideoCore::Freecam {

namespace {

constexpr float Pi = 3.14159265358979323846f;
constexpr float DegToRad = Pi / 180.0f;

constexpr float DefaultSpeed = 1.0f;    // view-space units per second
constexpr float DefaultFov = 45.0f;     // assumed vertical FOV of the game camera, degrees
constexpr float LookSpeed = 70.0f;      // degrees per second for keyboard look
constexpr float MouseSensitivity = 0.15f; // degrees per pixel
constexpr float FovRate = 20.0f;        // degrees per second

struct State {
    bool enabled = false;
    bool hide_hud = false;
    bool alt_depth = false;
    bool invert_vertical = false;
    bool invert_horizontal = false;

    // Camera position in the game camera's view space (x right, y up, z forward).
    Common::Vec3f position{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;   // degrees, positive turns right
    float pitch = 0.0f; // degrees, positive looks up
    float roll = 0.0f;  // degrees

    float speed = DefaultSpeed;
    float fov = DefaultFov;

    std::array<bool, static_cast<std::size_t>(Input::Count)> inputs{};
};

std::mutex state_mutex;
State state;
std::atomic<std::uint64_t> version{1};

void Bump() {
    version.fetch_add(1, std::memory_order_release);
}

bool Held(Input input) {
    return state.inputs[static_cast<std::size_t>(input)];
}

struct Basis {
    Common::Vec3f right;
    Common::Vec3f up;
    Common::Vec3f forward;
};

/// Camera basis (expressed in the game camera's view space) for the current orientation.
Basis GetBasis(float yaw_deg, float pitch_deg, float roll_deg) {
    const float cy = std::cos(yaw_deg * DegToRad), sy = std::sin(yaw_deg * DegToRad);
    const float cp = std::cos(pitch_deg * DegToRad), sp = std::sin(pitch_deg * DegToRad);
    const float cr = std::cos(roll_deg * DegToRad), sr = std::sin(roll_deg * DegToRad);

    // R = Ryaw * Rpitch * Rroll, the columns of R are the camera axes.
    // Rpitch * Rroll first:
    const Common::Vec3f pr_right{cr, -sr * cp, sr * sp};
    const Common::Vec3f pr_up{sr, cr * cp, -cr * sp};
    const Common::Vec3f pr_forward{0.0f, sp, cp};

    const auto apply_yaw = [cy, sy](const Common::Vec3f& v) {
        return Common::Vec3f{cy * v.x + sy * v.z, v.y, -sy * v.x + cy * v.z};
    };

    return {apply_yaw(pr_right), apply_yaw(pr_up), apply_yaw(pr_forward)};
}

} // Anonymous namespace

void SetEnabled(bool enabled) {
    std::scoped_lock lock{state_mutex};
    state.enabled = enabled;
    state.inputs.fill(false);
    Bump();
}

bool IsEnabled() {
    std::scoped_lock lock{state_mutex};
    return state.enabled;
}

void SetHideHud(bool hide) {
    std::scoped_lock lock{state_mutex};
    state.hide_hud = hide;
    Bump();
}

bool IsHudHidden() {
    std::scoped_lock lock{state_mutex};
    return state.hide_hud;
}

void SetAltDepth(bool alt) {
    std::scoped_lock lock{state_mutex};
    state.alt_depth = alt;
    Bump();
}

bool IsAltDepth() {
    std::scoped_lock lock{state_mutex};
    return state.alt_depth;
}

void SetInvertVertical(bool invert) {
    std::scoped_lock lock{state_mutex};
    state.invert_vertical = invert;
    Bump();
}

bool IsInvertVertical() {
    std::scoped_lock lock{state_mutex};
    return state.invert_vertical;
}

void SetInvertHorizontal(bool invert) {
    std::scoped_lock lock{state_mutex};
    state.invert_horizontal = invert;
    Bump();
}

bool IsInvertHorizontal() {
    std::scoped_lock lock{state_mutex};
    return state.invert_horizontal;
}

void Reset() {
    std::scoped_lock lock{state_mutex};
    state.position = {0.0f, 0.0f, 0.0f};
    state.yaw = 0.0f;
    state.pitch = 0.0f;
    state.roll = 0.0f;
    state.fov = DefaultFov;
    Bump();
}

void SetInput(Input input, bool pressed) {
    if (input >= Input::Count) {
        return;
    }
    std::scoped_lock lock{state_mutex};
    state.inputs[static_cast<std::size_t>(input)] = pressed;
}

void ReleaseAllInputs() {
    std::scoped_lock lock{state_mutex};
    state.inputs.fill(false);
}

void AddMouseLook(float dx, float dy) {
    std::scoped_lock lock{state_mutex};
    if (!state.enabled) {
        return;
    }
    state.yaw += dx * MouseSensitivity;
    state.pitch = std::clamp(state.pitch - dy * MouseSensitivity, -89.0f, 89.0f);
    Bump();
}

void AdjustSpeed(int steps) {
    std::scoped_lock lock{state_mutex};
    state.speed = std::clamp(state.speed * std::pow(1.25f, static_cast<float>(steps)), 0.001f,
                             100000.0f);
}

float GetSpeed() {
    std::scoped_lock lock{state_mutex};
    return state.speed;
}

float GetFov() {
    std::scoped_lock lock{state_mutex};
    return state.fov;
}

void Tick(float dt) {
    std::scoped_lock lock{state_mutex};
    if (!state.enabled || dt <= 0.0f) {
        return;
    }
    dt = std::min(dt, 0.1f);

    const auto axis = [](Input positive, Input negative) {
        return (Held(positive) ? 1.0f : 0.0f) - (Held(negative) ? 1.0f : 0.0f);
    };

    const float look_yaw = axis(Input::YawRight, Input::YawLeft);
    const float look_pitch = axis(Input::PitchUp, Input::PitchDown);
    const float look_roll = axis(Input::RollRight, Input::RollLeft);
    const float move_x = axis(Input::Right, Input::Left);
    const float move_y = axis(Input::Up, Input::Down);
    const float move_z = axis(Input::Forward, Input::Back);
    const float fov_change = axis(Input::FovIncrease, Input::FovDecrease);

    if (look_yaw == 0.0f && look_pitch == 0.0f && look_roll == 0.0f && move_x == 0.0f &&
        move_y == 0.0f && move_z == 0.0f && fov_change == 0.0f) {
        return;
    }

    float multiplier = 1.0f;
    if (Held(Input::Fast)) {
        multiplier *= 4.0f;
    }
    if (Held(Input::Slow)) {
        multiplier *= 0.25f;
    }

    state.yaw += look_yaw * LookSpeed * multiplier * dt;
    state.pitch =
        std::clamp(state.pitch + look_pitch * LookSpeed * multiplier * dt, -89.0f, 89.0f);
    state.roll += look_roll * LookSpeed * multiplier * dt;
    state.fov = std::clamp(state.fov + fov_change * FovRate * dt, 10.0f, 120.0f);

    const Basis basis = GetBasis(state.yaw, state.pitch, state.roll);
    const float distance = state.speed * multiplier * dt;
    state.position += (basis.right * move_x + basis.up * move_y + basis.forward * move_z) *
                      distance;

    Bump();
}

std::uint64_t GetVersion() {
    return version.load(std::memory_order_acquire);
}

ShaderData GetShaderData(float screen_aspect) {
    ShaderData data{};

    std::scoped_lock lock{state_mutex};
    if (!state.enabled) {
        data.rows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
        data.rows[1] = {0.0f, 1.0f, 0.0f, 0.0f};
        data.rows[2] = {0.0f, 0.0f, 1.0f, 0.0f};
        data.params = {0.0f, 1.0f, 1.0f, 0.0f};
        return data;
    }

    const Basis basis = GetBasis(state.yaw, state.pitch, state.roll);

    // View transform: new = R^T * (v - position). The rows of R^T are the camera axes.
    const std::array<Common::Vec3f, 3> axes{basis.right, basis.up, basis.forward};

    // Optional mirroring of the reconstructed view space, for games whose projection uses
    // the opposite screen orientation to the one assumed by the shader. M' = S * M * S.
    const std::array<float, 3> mirror{state.invert_horizontal ? -1.0f : 1.0f,
                                      state.invert_vertical ? -1.0f : 1.0f, 1.0f};

    for (std::size_t row = 0; row < 3; ++row) {
        const Common::Vec3f& a = axes[row];
        const float translation = -Common::Dot(a, state.position);
        data.rows[row] = {mirror[row] * a.x * mirror[0], mirror[row] * a.y * mirror[1],
                          mirror[row] * a.z * mirror[2], mirror[row] * translation};
    }

    const float tan_v = std::tan(state.fov * 0.5f * DegToRad);
    const float aspect = (std::isfinite(screen_aspect) && screen_aspect > 0.0f)
                             ? screen_aspect
                             : (400.0f / 240.0f);
    const u32 flags = (state.alt_depth ? 1u : 0u) | (state.hide_hud ? 2u : 0u);

    data.params = {1.0f, tan_v, tan_v * aspect, static_cast<float>(flags)};
    return data;
}

} // namespace VideoCore::Freecam
