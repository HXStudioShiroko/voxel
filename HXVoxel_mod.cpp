#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <d3d11.h>
#include <string>
#include <fstream>
#include <direct.h>
#include <vector>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "comdlg32.lib")

// ================= 数据结构 =================
struct ModProject {
    char modName[64] = "MyCustomMod";
    
    // 天空与光影
    bool useCustomSky = true;
    float skyColor[3] = {0.5f, 0.7f, 1.0f};
    char skyTexPath[MAX_PATH] = "";
    
    // 雾效
    bool fogEnable = true;
    float fogDensity = 0.01f;
    float fogColor[3] = {0.8f, 0.8f, 0.8f};
    
    // 地形 (检查这里，只留一份 flatMode)
    float noiseAmplitude = 1.0f;
    bool flatMode = false; 
    
    // ★ 新增属性
    bool noHeightLimit = true; 
    bool gridMode = false; 
    bool cyberRuinMode = false; // ★ 赛博废墟巨构
} modData;

// ================= 全局 D3D11 =================
ID3D11Device*            g_pd3dDevice = nullptr;
ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
IDXGISwapChain*          g_pSwapChain = nullptr;
ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;
HWND                     g_hwnd = nullptr;

// 前向声明
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// ================= 选择图片文件 =================
void SelectTextureFile() {
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = "Image Files\0*.png;*.jpg;*.jpeg\0All Files\0*.*\0";
    ofn.lpstrFile = modData.skyTexPath;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE) {
        // 成功获取到路径
    }
}

// ================= 导出 Mod 核心逻辑 =================
void ExportMod() {
    // 1. 建立 Mod 目录 (例如: mods/MyCustomMod/)
    std::string baseDir = "mods";
    std::string modDir = baseDir + "/" + modData.modName;
    
    _mkdir(baseDir.c_str());
    _mkdir(modDir.c_str());

    // 2. 拷贝贴图（如果选了的话）
    if (strlen(modData.skyTexPath) > 0) {
        std::string destPath = modDir + "/sky_texture.png"; // 统一命名为 png 确保读取方便
        CopyFileA(modData.skyTexPath, destPath.c_str(), FALSE);
    }

    // 3. 生成 JSON 文件 (手工拼接，无需第三方库)
    std::ofstream out(modDir + "/mod.json");
    if (out.is_open()) {
        out << "{\n";
        out << "  \"ModName\": \"" << modData.modName << "\",\n";
        
        out << "  \"Sky\": {\n";
        out << "    \"UseCustomTexture\": " << (strlen(modData.skyTexPath) > 0 ? "true" : "false") << ",\n";
        out << "    \"TexturePath\": \"sky_texture.png\",\n";
        out << "    \"ColorR\": " << modData.skyColor[0] << ",\n";
        out << "    \"ColorG\": " << modData.skyColor[1] << ",\n";
        out << "    \"ColorB\": " << modData.skyColor[2] << "\n";
        out << "  },\n";
        
        out << "  \"Fog\": {\n";
        out << "    \"Enable\": " << (modData.fogEnable ? "true" : "false") << ",\n";
        out << "    \"Density\": " << modData.fogDensity << ",\n";
        out << "    \"ColorR\": " << modData.fogColor[0] << ",\n";
        out << "    \"ColorG\": " << modData.fogColor[1] << ",\n";
        out << "    \"ColorB\": " << modData.fogColor[2] << "\n";
        out << "  },\n";
        
        out << "  \"Terrain\": {\n";
        out << "    \"NoiseAmplitude\": " << modData.noiseAmplitude << ",\n";
        out << "    \"FlatMode\": " << (modData.flatMode ? "true" : "false") << ",\n";
        // ★ 新增
        out << "    \"NoHeightLimit\": " << (modData.noHeightLimit ? "true" : "false") << ",\n";
        out << "    \"GridMode\": " << (modData.gridMode ? "true" : "false") << ",\n";
        // ★ 赛博废墟巨构
        out << "    \"CyberRuinMode\": " << (modData.cyberRuinMode ? "true" : "false") << "\n";
        out << "  }\n";
        out << "}\n";
        out.close();
        
        // 把原来的 MessageBoxA 改成这样
        MessageBoxW(g_hwnd, L"Mod 导出成功！文件已保存至 mods 文件夹。", L"Success", MB_OK | MB_ICONINFORMATION);
    }
}

// ================= 主函数 =================
int main(int, char**) {
    // 1. 创建 Win32 窗口
// 找到这两行，把 _T 删掉，前面加 L
    // 把这两行里的 L"..." 改回 "..."
    // 注意后面的 W
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, L"HXVoxelModEditor", NULL };
    RegisterClassExW(&wc);
    // 注意 L"..." 宽字符串
    g_hwnd = CreateWindowW(wc.lpszClassName, L"HXVoxel Mod 编辑器", WS_OVERLAPPEDWINDOW, 100, 100, 800, 600, NULL, NULL, wc.hInstance, NULL);

    if (!CreateDeviceD3D(g_hwnd)) {
        CleanupDeviceD3D();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(g_hwnd, SW_SHOWDEFAULT);
    UpdateWindow(g_hwnd);

    // 2. 初始化 ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();
    
    // ★ 核心修复：强制使用系统自带的黑体/雅黑，并加入中文字符集
    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\msyh.ttc", 20.0f, NULL, io.Fonts->GetGlyphRangesChineseFull());
    
    // 加上这句，如果加载失败，直接弹窗，不让它默默变成问号
    if (font == NULL) {
        MessageBoxW(NULL, L"找不到系统字体！", L"字体加载失败", MB_OK | MB_ICONERROR);
    }

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // 3. 主循环
    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        // 开启新的一帧
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // ================= 绘制 UI 面板 =================
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("Mod 配置中心", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove);

        ImGui::InputText("Mod 名称", modData.modName, IM_ARRAYSIZE(modData.modName));
        ImGui::Separator();

        // 天空设置
        if (ImGui::CollapsingHeader("天空与光影设置", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::ColorEdit3("天空颜色", modData.skyColor);
            if (ImGui::Button("导入天空贴图")) {
                SelectTextureFile();
            }
            ImGui::Text("当前贴图: %s", strlen(modData.skyTexPath) > 0 ? modData.skyTexPath : "无");
        }

        // 雾效设置
        if (ImGui::CollapsingHeader("雾效设置", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("启用雾效", &modData.fogEnable);
            if (modData.fogEnable) {
                ImGui::SliderFloat("雾效浓度", &modData.fogDensity, 0.0f, 0.1f, "%.3f");
                ImGui::ColorEdit3("雾效颜色", modData.fogColor);
            }
        }

        // 地形设置
        // 地形设置
        if (ImGui::CollapsingHeader("地形生成设置", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("噪声幅度", &modData.noiseAmplitude, 0.1f, 20.0f, "%.1f");
            ImGui::Checkbox("平坦模式（不生成地形）", &modData.flatMode);
            // ★ 新增
            ImGui::Checkbox("无高度限制（填满高度）", &modData.noHeightLimit);
            if (ImGui::Checkbox("矩阵模式（仅生成Stone，间隔8格）", &modData.gridMode))
                if (modData.gridMode) modData.cyberRuinMode = false;

            // ★ 赛博废墟巨构（与矩阵模式互斥，主程序里优先级更高）
            if (ImGui::Checkbox("赛博废墟巨构（钢骨巨构 + 工业废墟，全部 Stone）", &modData.cyberRuinMode))
                if (modData.cyberRuinMode) modData.gridMode = false;
            if (modData.cyberRuinMode) {
                ImGui::TextDisabled("巨型退台楼群 / 外露承重骨架 / 蜂巢窗洞 / 崩塌顶部 / 断头天桥");
            }
        }

        ImGui::Separator();
        ImGui::Spacing();

        // 导出按钮
        if (ImGui::Button("导出 Mod 包", ImVec2(200, 40))) {
            ExportMod();
        }

        ImGui::End();
        // ================================================
        // ================================================

        // 渲染
        ImGui::Render();
        const float clear_color_with_alpha[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, NULL);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0); // 垂直同步
    }

    // 清理
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(g_hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

// ================= D3D11 底层设施 =================
bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0; sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    if (D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext) != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, NULL, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
    case WM_SIZE:
        if (g_pd3dDevice != NULL && wParam != SIZE_MINIMIZED) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0; // 禁用 ALT 键弹出菜单
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}