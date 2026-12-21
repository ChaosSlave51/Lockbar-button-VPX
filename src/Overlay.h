// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cstdint>
#include <vector>

using LampColor = std::array<std::uint8_t, 3>;

class Overlay {
public:
    void Show(LampColor color, int xPercent, int yPercent, int sizePercent);
    void Hide();
    void Close();

private:
    bool Paint(POINT position, int diameter, LampColor color);

    HWND playfield_ = nullptr;
    HWND window_ = nullptr;
    HINSTANCE instance_ = nullptr;
    bool visible_ = false;
    LampColor color_{};
    POINT position_{};
    int diameter_ = 0;
    std::vector<std::uint32_t> artwork_;
    int artworkDiameter_ = 0;
};
