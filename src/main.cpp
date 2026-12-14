// Opens a Windows window, sets up Direct3D 11 and runs the ImGui frame loop.
#include "Gui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <windows.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static ID3D11Device* device = nullptr;
static ID3D11DeviceContext* context = nullptr;
static IDXGISwapChain* swapChain = nullptr;
static ID3D11RenderTargetView* target = nullptr;

static void createTarget() {
    ID3D11Texture2D* back = nullptr;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&back)))) return;
    device->CreateRenderTargetView(back, nullptr, &target);
    back->Release();
}

static bool createDevice(HWND window) {
    DXGI_SWAP_CHAIN_DESC desc = {};
    desc.BufferCount = 2;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = window;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                             D3D11_SDK_VERSION, &desc, &swapChain, &device, nullptr, &context)))
        return false;
    createTarget();
    return true;
}

static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, w, l)) return 1;
    if (message == WM_SIZE && target && w != SIZE_MINIMIZED) {
        target->Release();
        target = nullptr;
        swapChain->ResizeBuffers(0, LOWORD(l), HIWORD(l), DXGI_FORMAT_UNKNOWN, 0);
        createTarget();
    }
    if (message == WM_GETMINMAXINFO) reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize = {950, 650};
    if (message == WM_ERASEBKGND) return 1;  // every frame covers the window, so erasing only adds flicker
    if (message == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(window, message, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    const float scale = GetDpiForSystem() / 96.0f;

    WNDCLASSW wc = {};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"HospitalQueue";
    RegisterClassW(&wc);
    HWND window = CreateWindowW(wc.lpszClassName, L"Hospital waiting lists", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, static_cast<int>(1100 * scale), static_cast<int>(700 * scale),
                                nullptr, nullptr, instance, nullptr);
    if (!window || !createDevice(window)) {
        MessageBoxW(nullptr, L"Couldn't start Direct3D 11.", L"Hospital waiting lists", MB_ICONERROR);
        return 1;
    }

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(device, context);

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    Gui gui(std::filesystem::path(exe).replace_filename("patients.txt"), scale);
    ShowWindow(window, SW_SHOWDEFAULT);

    MSG msg = {};
    while (msg.message != WM_QUIT) {
        if (IsIconic(window)) WaitMessage();  // nothing to draw while minimised
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        gui.draw();
        ImGui::Render();
        context->OMSetRenderTargets(1, &target, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (FAILED(swapChain->Present(1, 0))) break;  // waits for the screen refresh
    }
    return 0;  // Windows frees the window and graphics objects
}
