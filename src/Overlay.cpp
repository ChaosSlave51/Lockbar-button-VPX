// SPDX-License-Identifier: GPL-3.0-or-later
#include "Overlay.h"
#include "Resource.h"

#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwchar>

namespace {
constexpr wchar_t overlayClass[] = L"VPXLockbarButtonOverlay";
using Microsoft::WRL::ComPtr;

BOOL CALLBACK FindPlayfield(HWND window, LPARAM result) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(window))
        return TRUE;
    wchar_t title[128]{};
    GetWindowTextW(window, title, 128);
    constexpr wchar_t playerTitle[] = L"Visual Pinball Player";
    if (wcsncmp(title, playerTitle, std::size(playerTitle) - 1) != 0)
        return TRUE;
    *reinterpret_cast<HWND*>(result) = window;
    return FALSE;
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (message == WM_NCHITTEST)
        return HTTRANSPARENT;
    return DefWindowProcW(window, message, wParam, lParam);
}

struct ComApartment {
    HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComApartment() {
        if (SUCCEEDED(status))
            CoUninitialize();
    }
};

WICRect VisibleBounds(IWICBitmapSource& image, UINT width, UINT height) {
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * height);
    if (FAILED(image.CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size() * 4),
        reinterpret_cast<BYTE*>(pixels.data()))))
        return {};

    UINT left = width, top = height, right = 0, bottom = 0;
    for (UINT y = 0; y < height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            // Ignore the nearly transparent antialiasing pixels when measuring the rim.
            if ((pixels[static_cast<std::size_t>(y) * width + x] >> 24) < 24)
                continue;
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x + 1);
            bottom = std::max(bottom, y + 1);
        }
    }
    if (left >= right || top >= bottom)
        return {};
    return {static_cast<INT>(left), static_cast<INT>(top), static_cast<INT>(right - left), static_cast<INT>(bottom - top)};
}

std::vector<std::uint32_t> LoadArtwork(HINSTANCE module, UINT diameter) {
    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(IDR_ACTION_BUTTON_ART), RT_RCDATA);
    if (!resource)
        return {};
    const DWORD byteCount = SizeofResource(module, resource);
    auto* bytes = static_cast<BYTE*>(LockResource(LoadResource(module, resource)));
    if (!bytes || !byteCount)
        return {};

    const ComApartment com;
    if (FAILED(com.status) && com.status != RPC_E_CHANGED_MODE)
        return {};
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    UINT width = 0, height = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(bytes, byteCount)) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(frame->GetSize(&width, &height)) || !width || !height ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
            nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        return {};

    const WICRect bounds = VisibleBounds(*converter.Get(), width, height);
    ComPtr<IWICBitmapClipper> cropped;
    ComPtr<IWICBitmapScaler> scaled;
    if (bounds.Width == 0 || bounds.Height == 0 ||
        FAILED(factory->CreateBitmapClipper(&cropped)) ||
        FAILED(cropped->Initialize(converter.Get(), &bounds)) ||
        FAILED(factory->CreateBitmapScaler(&scaled)) ||
        FAILED(scaled->Initialize(cropped.Get(), diameter, diameter, WICBitmapInterpolationModeFant)))
        return {};

    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(diameter) * diameter);
    if (FAILED(scaled->CopyPixels(nullptr, diameter * 4, static_cast<UINT>(pixels.size() * 4),
        reinterpret_cast<BYTE*>(pixels.data()))))
        return {};

    // Flatten the lens face while preserving the PNG's antialiased outer edge.
    // Convert from WIC's premultiplied channels to straight RGB before changing alpha.
    const float center = (static_cast<float>(diameter) - 1.0f) * 0.5f;
    const float faceRadius = static_cast<float>(diameter) * 0.47f;
    for (UINT y = 0; y < diameter; ++y) {
        for (UINT x = 0; x < diameter; ++x) {
            auto& pixel = pixels[static_cast<std::size_t>(y) * diameter + x];
            const auto sourceAlpha = pixel >> 24;
            const float dx = static_cast<float>(x) - center;
            const float dy = static_cast<float>(y) - center;
            const bool opaque = sourceAlpha >= 224 || dx * dx + dy * dy <= faceRadius * faceRadius;
            const auto unpack = [&](unsigned shift) {
                return sourceAlpha ? std::min(255u, (((pixel >> shift) & 0xff) * 255u + sourceAlpha / 2) / sourceAlpha) : 0u;
            };
            const auto alpha = opaque ? 255u : sourceAlpha;
            pixel = (alpha << 24) | (unpack(16) << 16) | (unpack(8) << 8) | unpack(0);
        }
    }
    return pixels;
}

void TintArtwork(const std::vector<std::uint32_t>& artwork, LampColor lamp, std::uint32_t* output) {
    const int brightness = *std::max_element(lamp.begin(), lamp.end());
    for (const std::uint32_t pixel : artwork) {
        const int alpha = static_cast<int>(pixel >> 24);
        if (!alpha) {
            *output++ = 0;
            continue;
        }
        const int red = (pixel >> 16) & 0xff;
        const int green = (pixel >> 8) & 0xff;
        const int blue = pixel & 0xff;
        const int peak = std::max({red, green, blue});
        const int white = std::min({red, green, blue});
        const int shade = (2 * peak + white) / 3;
        const int detail = (22 * peak + 24 * white) / 255;
        const int specular = std::max(0, white - 208) * brightness / (255 * 3);

        // Keep the same molded detail in the unlit burgundy lens. During a fade,
        // blend toward the lamp hue and reserve neutral light for the brightest glints.
        const auto channel = [&](unsigned index, int unlit) {
            const int lit = (unlit * (255 - brightness) + shade * lamp[index] + 127) / 255;
            const int value = std::min(255, lit + specular);
            return static_cast<std::uint32_t>((value * alpha + 127) / 255);
        };
        *output++ = (static_cast<std::uint32_t>(alpha) << 24) |
            (channel(0, 11 + detail) << 16) | (channel(1, 3 + detail / 3) << 8) | channel(2, 5 + detail / 2);
    }
}
}

bool Overlay::Paint(POINT position, int diameter, LampColor color) {
    if (artworkDiameter_ != diameter) {
        auto artwork = LoadArtwork(instance_, diameter);
        if (artwork.empty())
            return false;
        artwork_ = std::move(artwork);
        artworkDiameter_ = diameter;
    }

    HDC screen = GetDC(nullptr);
    if (!screen)
        return false;
    HDC drawing = CreateCompatibleDC(screen);
    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = diameter;
    bitmapInfo.bmiHeader.biHeight = -diameter;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = drawing ? CreateDIBSection(drawing, &bitmapInfo, DIB_RGB_COLORS, &pixels, nullptr, 0) : nullptr;
    bool painted = false;
    if (bitmap) {
        TintArtwork(artwork_, color, static_cast<std::uint32_t*>(pixels));
        HGDIOBJ old = SelectObject(drawing, bitmap);
        POINT origin{};
        SIZE size{diameter, diameter};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        painted = UpdateLayeredWindow(window_, screen, &position, &size, drawing, &origin, 0, &blend, ULW_ALPHA) != FALSE;
        SelectObject(drawing, old);
        DeleteObject(bitmap);
    }
    if (drawing)
        DeleteDC(drawing);
    ReleaseDC(nullptr, screen);
    return painted;
}

void Overlay::Show(LampColor color, int xPercent, int yPercent, int sizePercent) {
    if (!IsWindow(playfield_)) {
        playfield_ = nullptr;
        EnumWindows(FindPlayfield, reinterpret_cast<LPARAM>(&playfield_));
    }
    if (!playfield_ || !IsWindowVisible(playfield_) || IsIconic(playfield_)) {
        Hide();
        return;
    }

    RECT client{};
    POINT origin{};
    if (!GetClientRect(playfield_, &client) || !ClientToScreen(playfield_, &origin) || client.right < 32 || client.bottom < 32) {
        Hide();
        return;
    }
    const int diameter = std::max(14, static_cast<int>(std::min(client.right, client.bottom) * sizePercent / 100));
    const int half = diameter / 2;
    const POINT position{
        origin.x + std::clamp(client.right * xPercent / 100 - half, 0L, std::max(0L, client.right - diameter)),
        origin.y + std::clamp(client.bottom * yPercent / 100 - half, 0L, std::max(0L, client.bottom - diameter))
    };

    if (!instance_) {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&overlayClass), &module))
            return;
        WNDCLASSW windowClass{};
        windowClass.hInstance = module;
        windowClass.lpfnWndProc = WindowProc;
        windowClass.lpszClassName = overlayClass;
        if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return;
        instance_ = module;
    }
    if (!IsWindow(window_)) {
        window_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
            overlayClass, L"VPX LockbarButton", WS_POPUP, 0, 0, 0, 0, playfield_, nullptr, instance_, nullptr);
        diameter_ = 0;
        visible_ = false;
        if (!window_)
            return;
    }
    if (color != color_ || diameter != diameter_ || position.x != position_.x || position.y != position_.y) {
        if (!Paint(position, diameter, color))
            return;
        diameter_ = diameter;
        position_ = position;
        color_ = color;
    }
    // Windows keeps the owned overlay above the playfield as their group moves in the Z order.
    if (!visible_)
        visible_ = SetWindowPos(window_, nullptr, 0, 0, 0, 0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW) != FALSE;
}

void Overlay::Hide() {
    if (visible_ && IsWindow(window_))
        ShowWindow(window_, SW_HIDE);
    visible_ = false;
}

void Overlay::Close() {
    if (IsWindow(window_))
        DestroyWindow(window_);
    if (instance_)
        UnregisterClassW(overlayClass, instance_);
    instance_ = nullptr;
    window_ = nullptr;
    playfield_ = nullptr;
    visible_ = false;
}
