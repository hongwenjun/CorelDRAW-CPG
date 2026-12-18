// lycpg_ui.cpp - 蘭雅 CPG 工具箱 Dear ImGui 界面实现
//
// 渲染：Direct3D 11 + imgui_impl_win32 + imgui_impl_dx11（imgui-docking 分支）
// 窗口：无边框弹出窗口，作为 CorelDRAW 主窗口的附属窗口（始终位于其上方），
//       由 WM_TIMER 驱动渲染，不阻塞 CorelDRAW 自身的消息循环。
// 兼容：中文 UTF-8 源文件（Makefile 中使用 /source-charset:utf-8）。

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "lycpg_ui.h"

#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi.h>
#include <imm.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// 定义在 WinData.cpp，用于定位 %USERPROFILE%\lyvba 配置目录
char *GetUserDir(const char *dirName);

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include "WinData.h"
#include "resource.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#if defined(__cpp_char8_t)
#define LY_U8(s) reinterpret_cast<const char*>(u8##s)
#else
#define LY_U8(s) u8##s
#endif

namespace {

// ---------------------------------------------------------------------------
// 布局常量（逻辑像素，96 DPI；实际尺寸乘以 g_scale）
// ---------------------------------------------------------------------------
const float kHeaderH = 34.0f;
const float kHeaderBtnW = 30.0f;
const float kHeaderBtnH = 24.0f;
const float kPadX = 10.0f;
const float kButtonH = 27.0f;
const float kLogBoxH = 62.0f;
const float kLogTitleH = 16.0f;
const float kLogPadTop = 8.0f;
const float kLogGap = 4.0f;
const float kLogPadBottom = 8.0f;
const float kMinW = 200.0f;
const float kMinH = 300.0f;
const float kDefaultW = 250.0f;
const float kDefaultH = 480.0f;

const wchar_t kClassName[] = L"LycpgImGuiWindow";
const wchar_t kWindowTitle[] = L"蘭雅 CPG 工具箱";

const UINT_PTR kTimerRender = 1;
const UINT kTimerActiveMs = 16; // 窗口激活时约 60 FPS
const UINT kTimerIdleMs = 80;   // 窗口非激活时约 12 FPS，降低占用

// ---------------------------------------------------------------------------
// 主题配色（预置主题，可在界面右上角主题按钮中切换并持久化）
// ---------------------------------------------------------------------------
struct Palette {
  const char *name;
  bool dark;
  int windowBg;    // 主背景
  int headerA;     // 标题栏渐变起始
  int headerB;     // 标题栏渐变结束
  int headerLine;  // 标题栏下边线
  int cardBg;      // 日志框等卡片背景
  int cardBorder;  // 卡片边框
  int line;        // 区块分隔线
  int text;        // 主文字
  int textDim;     // 次级说明文字
  int textDisabled;
  int accent;      // 强调色
  int accentText;  // 强调色上的文字/徽标文字
  int inputBg, inputHover, inputActive, inputBorder;
  int button, buttonHover, buttonActive, buttonBorder, buttonText;
  int primary, primaryHover, primaryActive, primaryBorder, primaryText;
  int toggleOff, toggleOffHover, toggleOn, toggleKnob;
  int headerBtnHover, headerBtnIconHover;
  int closeHover;
  int popupBg;
  int logInfoDot, logInfoText;
  int logOkDot, logOkText;
  int logWarnDot, logWarnText;
  int logErrDot, logErrText;
  int scrollGrab, scrollGrabHover, scrollGrabActive;
};

Palette MakeTheme(const char *name, bool dark, int windowBg, int headerA, int headerB, int headerLine, int cardBg,
                  int cardBorder, int line, int text, int textDim, int textDisabled, int accent, int accentText,
                  int inputBg, int inputHover, int inputActive, int inputBorder, int button, int buttonHover,
                  int buttonActive, int buttonBorder, int buttonText, int primary, int primaryHover, int primaryActive,
                  int primaryBorder, int primaryText, int toggleOff, int toggleOffHover, int toggleOn, int toggleKnob,
                  int headerBtnHover, int headerBtnIconHover, int closeHover, int popupBg, int logInfoDot,
                  int logInfoText, int logOkDot, int logOkText, int logWarnDot, int logWarnText, int logErrDot,
                  int logErrText, int scrollGrab, int scrollGrabHover, int scrollGrabActive) {
  Palette p;
  p.name = name;
  p.dark = dark;
  p.windowBg = windowBg;
  p.headerA = headerA;
  p.headerB = headerB;
  p.headerLine = headerLine;
  p.cardBg = cardBg;
  p.cardBorder = cardBorder;
  p.line = line;
  p.text = text;
  p.textDim = textDim;
  p.textDisabled = textDisabled;
  p.accent = accent;
  p.accentText = accentText;
  p.inputBg = inputBg;
  p.inputHover = inputHover;
  p.inputActive = inputActive;
  p.inputBorder = inputBorder;
  p.button = button;
  p.buttonHover = buttonHover;
  p.buttonActive = buttonActive;
  p.buttonBorder = buttonBorder;
  p.buttonText = buttonText;
  p.primary = primary;
  p.primaryHover = primaryHover;
  p.primaryActive = primaryActive;
  p.primaryBorder = primaryBorder;
  p.primaryText = primaryText;
  p.toggleOff = toggleOff;
  p.toggleOffHover = toggleOffHover;
  p.toggleOn = toggleOn;
  p.toggleKnob = toggleKnob;
  p.headerBtnHover = headerBtnHover;
  p.headerBtnIconHover = headerBtnIconHover;
  p.closeHover = closeHover;
  p.popupBg = popupBg;
  p.logInfoDot = logInfoDot;
  p.logInfoText = logInfoText;
  p.logOkDot = logOkDot;
  p.logOkText = logOkText;
  p.logWarnDot = logWarnDot;
  p.logWarnText = logWarnText;
  p.logErrDot = logErrDot;
  p.logErrText = logErrText;
  p.scrollGrab = scrollGrab;
  p.scrollGrabHover = scrollGrabHover;
  p.scrollGrabActive = scrollGrabActive;
  return p;
}

// clang-format off
const Palette kThemes[] = {
  // 1. 深空蓝（默认）
  MakeTheme(LY_U8("深空蓝"), true,
    0x101319, 0x1D2434, 0x181E2B, 0x2A3447, 0x0B0E14, 0x1F2735, 0x252E3E,
    0xE8EDF7, 0x8A95A9, 0x5F6B7F, 0x4F8DFF, 0x93BAFF,
    0x1A212E, 0x212A3A, 0x253045, 0x283246,
    0x212A39, 0x2C3A52, 0x38496A, 0x323F56, 0xE4EAF5,
    0x3D79EE, 0x5290FF, 0x2E66D4, 0x6AA0FF, 0xFFFFFF,
    0x2E3849, 0x3A4558, 0x3E7BF2, 0xFFFFFF,
    0x2A3448, 0xFFFFFF, 0xE5484D, 0x171C26,
    0x4F8DFF, 0xC3CCDC, 0x4CC38A, 0x8EE0B8, 0xF2B84B, 0xF2CA7E, 0xFF6B6B, 0xFF9595,
    0x2E384A, 0x3D4B63, 0x4F6180),
  // 2. 森野绿（呼应工具栏绿色图标）
  MakeTheme(LY_U8("森野绿"), true,
    0x0D1512, 0x18271F, 0x121D17, 0x274436, 0x09100D, 0x1F3A2E, 0x254234,
    0xE6F2EA, 0x86A392, 0x5A7565, 0x3FB984, 0x8FE0BC,
    0x16231C, 0x1D2F25, 0x233B2D, 0x2A4536,
    0x1C2E24, 0x274234, 0x315642, 0x2F4C3B, 0xE2F1E8,
    0x2F9E6E, 0x3FBD86, 0x257F59, 0x6ED3A6, 0xFFFFFF,
    0x263C30, 0x335244, 0x34AE7C, 0xFFFFFF,
    0x24382D, 0xFFFFFF, 0xE5484D, 0x142019,
    0x3FB984, 0xC8DBD0, 0x5CD69B, 0x9BEBC4, 0xE9BE5C, 0xF2D28A, 0xEF7373, 0xFFA0A0,
    0x294135, 0x365646, 0x44705A),
  // 3. 极光紫
  MakeTheme(LY_U8("极光紫"), true,
    0x12101C, 0x221D3A, 0x181428, 0x35305A, 0x0B0914, 0x2A2445, 0x2D2850,
    0xEEEAFB, 0x9A90B8, 0x6A6185, 0x9B7BFF, 0xC3AEFF,
    0x1B1730, 0x251F41, 0x2D2750, 0x352E58,
    0x241E3A, 0x31294F, 0x3E3465, 0x3B3360, 0xEDE8FB,
    0x7B5CF0, 0x9276FF, 0x6347D4, 0xA48BFF, 0xFFFFFF,
    0x2F284A, 0x40365F, 0x8B6BFF, 0xFFFFFF,
    0x2D2647, 0xFFFFFF, 0xE5484D, 0x1A162C,
    0x9B7BFF, 0xCFC7E6, 0x5BD6A0, 0x9AE8C5, 0xF0B95C, 0xF4D28F, 0xFF7272, 0xFFA1A1,
    0x342C55, 0x443A6E, 0x574A8A),
  // 4. 琥珀暖棕
  MakeTheme(LY_U8("琥珀暖棕"), true,
    0x17120D, 0x2A2018, 0x1E1711, 0x47372A, 0x100C08, 0x3A2C20, 0x3A2D22,
    0xF5EDE3, 0xB49B84, 0x7D6855, 0xE89A3C, 0xF5C078,
    0x241C15, 0x31261C, 0x3C2F22, 0x46362A,
    0x2C2219, 0x3E3023, 0x4E3D2C, 0x4C3A2B, 0xF3E9DA,
    0xD9822B, 0xEE9D48, 0xB96A1F, 0xF0B877, 0xFFFFFF,
    0x3B2E23, 0x4E3D2E, 0xE0903A, 0xFFFFFF,
    0x3A2C20, 0xFFFFFF, 0xE5484D, 0x221912,
    0xE89A3C, 0xE2D5C4, 0x6FCF8E, 0xA8E6BC, 0xF2BE5A, 0xF7D692, 0xF06C6C, 0xFFA3A3,
    0x453527, 0x584434, 0x6D5541),
  // 5. 纸白浅色
  MakeTheme(LY_U8("纸白浅色"), false,
    0xF4F6FA, 0xFFFFFF, 0xEEF2F8, 0xD5DDE9, 0xFFFFFF, 0xD7DFEB, 0xD5DDE9,
    0x1E2837, 0x5D6B7E, 0x9AA6B6, 0x2F6FE4, 0x245BC2,
    0xFFFFFF, 0xF3F6FB, 0xE9EFF9, 0xC9D4E3,
    0xEDF2F9, 0xE1EAF6, 0xD5E1F2, 0xC6D3E5, 0x243247,
    0x2F6FE4, 0x4A85F0, 0x245BC2, 0x6E9DF2, 0xFFFFFF,
    0xCBD5E3, 0xB8C5D8, 0x2F6FE4, 0xFFFFFF,
    0xE3EAF5, 0x1E2837, 0xE5484D, 0xFFFFFF,
    0x2F6FE4, 0x334155, 0x1E9E63, 0x167A4C, 0xD68A0C, 0xA96A00, 0xD94141, 0xB02E2E,
    0xC3CEDD, 0xAEBCCF, 0x97A8C0),
  // 6. 玫瑰夜
  MakeTheme(LY_U8("玫瑰夜"), true,
    0x1A1015, 0x2E1B24, 0x21141B, 0x4D2D3B, 0x120A0F, 0x3E2530, 0x3D2631,
    0xFAEAF0, 0xB8939F, 0x826671, 0xF25C8C, 0xFFA6C2,
    0x281922, 0x36212D, 0x432938, 0x4C2E3D,
    0x301E28, 0x452B39, 0x573547, 0x523343, 0xF7E5ED,
    0xE04C80, 0xF46594, 0xBF3A69, 0xFF9CBB, 0xFFFFFF,
    0x452F3A, 0x5B3D4C, 0xE85A8E, 0xFFFFFF,
    0x3A2330, 0xFFFFFF, 0xE5484D, 0x25161E,
    0xF25C8C, 0xE6D2DA, 0x59D39B, 0x9BE9C5, 0xF0B85C, 0xF5D390, 0xFF6E7E, 0xFFA3AE,
    0x452E3A, 0x5A3C4B, 0x724B5E),
};
// clang-format on

const int kThemeCount = (int)(sizeof(kThemes) / sizeof(kThemes[0]));

inline ImU32 Col(int rgb, float a = 1.0f) {
  return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, (int)(a * 255.0f + 0.5f));
}

inline ImVec4 Vec4(int rgb, float a = 1.0f) {
  return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}

// ---------------------------------------------------------------------------
// 状态
// ---------------------------------------------------------------------------
struct LogEntry {
  std::string time;
  std::string text;
  int level;
};

HWND g_hwnd = nullptr;
HWND g_owner = nullptr;
HINSTANCE g_hinst = nullptr;
bool g_open = false;
bool g_inFrame = false;
bool g_collapsed = false;
int g_restoreW = 0;
int g_restoreH = 0;
float g_scale = 1.0f;
double g_tol = 0.0;
bool g_debugMode = false;
bool g_pendingCollapse = false;
bool g_wantClose = false;
bool g_logScroll = false;
UINT g_timerMs = kTimerActiveMs;
LycpgActionCallback g_actionCb = nullptr;
std::vector<LogEntry> g_log;

// 主题 / 图标 / 输入
int g_themeIndex = 0;
bool g_openThemePopup = false;
ID3D11ShaderResourceView *g_iconSrv = nullptr; // 标题栏使用的 LYVBA.ico 图标纹理
bool g_tolInputActive = false;                 // 容差输入框是否处于编辑状态
HHOOK g_kbHook = nullptr;                      // 容差输入的主键盘底层按键钩子

// Direct3D 11
ID3D11Device *g_device = nullptr;
ID3D11DeviceContext *g_context = nullptr;
IDXGISwapChain *g_swapChain = nullptr;
ID3D11RenderTargetView *g_rtv = nullptr;
bool g_occluded = false;
UINT g_resizeW = 0;
UINT g_resizeH = 0;

// ImGui 后端初始化标记
bool g_win32Inited = false;
bool g_dx11Inited = false;

inline const Palette &T() { return kThemes[g_themeIndex]; }

// ---------------------------------------------------------------------------
// 主题持久化（%USERPROFILE%\lyvba\lycpg_theme.dat）
// ---------------------------------------------------------------------------
int LoadThemeSetting() {
  char *dir = GetUserDir("lyvba");
  if (!dir) return 0;
  char path[MAX_PATH];
  sprintf_s(path, sizeof(path), "%s\\lycpg_theme.dat", dir);
  FILE *f = nullptr;
  if (fopen_s(&f, path, "rb") != 0 || !f) return 0;
  int v = -1;
  size_t n = fread(&v, sizeof(v), 1, f);
  fclose(f);
  if (n != 1 || v < 0 || v >= kThemeCount) return 0;
  return v;
}

void SaveThemeSetting() {
  char *dir = GetUserDir("lyvba");
  if (!dir) return;
  char path[MAX_PATH];
  sprintf_s(path, sizeof(path), "%s\\lycpg_theme.dat", dir);
  FILE *f = nullptr;
  if (fopen_s(&f, path, "wb") != 0 || !f) return;
  int v = g_themeIndex;
  fwrite(&v, sizeof(v), 1, f);
  fclose(f);
}

inline float S(float v) { return v * g_scale; }
int ScaleI(float v) { return (int)(v * g_scale + 0.5f); }
int HeaderHeightPx() { return ScaleI(kHeaderH); }

// ---------------------------------------------------------------------------
// 前向声明
// ---------------------------------------------------------------------------
LRESULT CALLBACK LycpgWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
void RenderFrame();
void BuildUI();
void ShutdownRendering();
void SaveGeometry();
void SetRenderTimer(HWND hWnd, UINT ms);
bool CreateIconTexture(int px);
void UninstallKeyboardHook();
void ApplyThemeColors();

// ---------------------------------------------------------------------------
// 工具函数
// ---------------------------------------------------------------------------
RECT GetWorkArea(HWND hwnd) {
  HMONITOR mon = (hwnd && IsWindow(hwnd)) ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)
                                          : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  MONITORINFO mi;
  mi.cbSize = sizeof(mi);
  if (mon && GetMonitorInfoW(mon, &mi)) return mi.rcWork;
  RECT r = {0, 0, 1920, 1080};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
  return r;
}

float ComputeScale(HWND owner) {
  HMONITOR mon = (owner && IsWindow(owner)) ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST)
                                            : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  float s = ImGui_ImplWin32_GetDpiScaleForMonitor(mon);
  if (!(s > 0.1f) || s > 8.0f) s = 1.0f;
  return s;
}

void ApplyThemeColors() {
  const Palette &t = T();
  ImGuiStyle &st = ImGui::GetStyle();

  st.Colors[ImGuiCol_Text] = Vec4(t.text);
  st.Colors[ImGuiCol_TextDisabled] = Vec4(t.textDisabled);
  st.Colors[ImGuiCol_WindowBg] = Vec4(t.windowBg);
  st.Colors[ImGuiCol_ChildBg] = Vec4(t.cardBg);
  st.Colors[ImGuiCol_PopupBg] = Vec4(t.popupBg, 0.99f);
  st.Colors[ImGuiCol_Border] = Vec4(t.inputBorder);
  st.Colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

  st.Colors[ImGuiCol_FrameBg] = Vec4(t.inputBg);
  st.Colors[ImGuiCol_FrameBgHovered] = Vec4(t.inputHover);
  st.Colors[ImGuiCol_FrameBgActive] = Vec4(t.inputActive);
  st.Colors[ImGuiCol_TitleBg] = Vec4(t.headerB);
  st.Colors[ImGuiCol_TitleBgActive] = Vec4(t.headerA);

  st.Colors[ImGuiCol_Button] = Vec4(t.button);
  st.Colors[ImGuiCol_ButtonHovered] = Vec4(t.buttonHover);
  st.Colors[ImGuiCol_ButtonActive] = Vec4(t.buttonActive);

  st.Colors[ImGuiCol_ScrollbarBg] = Vec4(t.cardBorder, t.dark ? 0.25f : 0.45f);
  st.Colors[ImGuiCol_ScrollbarGrab] = Vec4(t.scrollGrab);
  st.Colors[ImGuiCol_ScrollbarGrabHovered] = Vec4(t.scrollGrabHover);
  st.Colors[ImGuiCol_ScrollbarGrabActive] = Vec4(t.scrollGrabActive);

  st.Colors[ImGuiCol_CheckMark] = Vec4(t.accent);
  st.Colors[ImGuiCol_SliderGrab] = Vec4(t.accent);
  st.Colors[ImGuiCol_SliderGrabActive] = Vec4(t.primaryHover);
  st.Colors[ImGuiCol_Header] = Vec4(t.button);
  st.Colors[ImGuiCol_HeaderHovered] = Vec4(t.buttonHover);
  st.Colors[ImGuiCol_HeaderActive] = Vec4(t.buttonActive);
  st.Colors[ImGuiCol_Separator] = Vec4(t.line);
  st.Colors[ImGuiCol_SeparatorHovered] = Vec4(t.accent, 0.75f);
  st.Colors[ImGuiCol_SeparatorActive] = Vec4(t.accent);
  st.Colors[ImGuiCol_TextSelectedBg] = Vec4(t.accent, 0.35f);
  st.Colors[ImGuiCol_NavCursor] = Vec4(t.accent);
  st.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.45f);
  st.Colors[ImGuiCol_ResizeGrip] = Vec4(t.cardBorder, 0.5f);
  st.Colors[ImGuiCol_ResizeGripHovered] = Vec4(t.accent, 0.65f);
  st.Colors[ImGuiCol_ResizeGripActive] = Vec4(t.accent);
}

void SetupStyle() {
  ImGuiStyle &st = ImGui::GetStyle();

  st.WindowPadding = ImVec2(0.0f, 0.0f);
  st.FramePadding = ImVec2(7.0f, 4.0f);
  st.ItemSpacing = ImVec2(6.0f, 4.0f);
  st.ItemInnerSpacing = ImVec2(5.0f, 4.0f);
  st.ScrollbarSize = 8.0f;
  st.GrabMinSize = 8.0f;

  st.WindowRounding = 0.0f;
  st.ChildRounding = 8.0f;
  st.FrameRounding = 6.0f;
  st.PopupRounding = 6.0f;
  st.ScrollbarRounding = 8.0f;
  st.GrabRounding = 6.0f;

  st.WindowBorderSize = 0.0f;
  st.ChildBorderSize = 1.0f;
  st.FrameBorderSize = 1.0f;
  st.PopupBorderSize = 1.0f;

  ApplyThemeColors();

  st.ScaleAllSizes(g_scale);
}

void LoadFonts(ImGuiIO &io) {
  static const char *candidates[] = {
      "C:\\Windows\\Fonts\\msyh.ttc",  // 微软雅黑
      "C:\\Windows\\Fonts\\msyh.ttf",
      "C:\\Windows\\Fonts\\simhei.ttf", // 黑体
      "C:\\Windows\\Fonts\\simsun.ttc", // 宋体

  };
  const ImWchar *ranges = io.Fonts->GetGlyphRangesChineseSimplifiedCommon();
  ImFontConfig cfg;
  cfg.OversampleH = 2;
  cfg.OversampleV = 1;
  cfg.PixelSnapH = false;

  ImFont *font = nullptr;
  for (const char *file : candidates) {
    DWORD attr = GetFileAttributesA(file);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
    font = io.Fonts->AddFontFromFileTTF(file, 17.0f, &cfg, ranges);
    if (font) break;
  }
  if (!font) io.Fonts->AddFontDefault();
}

// ---------------------------------------------------------------------------
// 自绘控件
// ---------------------------------------------------------------------------
bool UIButton(const char *label, ImVec2 size, bool primary = false) {
  const Palette &t = T();
  ImGui::PushStyleColor(ImGuiCol_Button, Vec4(primary ? t.primary : t.button));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Vec4(primary ? t.primaryHover : t.buttonHover));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, Vec4(primary ? t.primaryActive : t.buttonActive));
  ImGui::PushStyleColor(ImGuiCol_Border, Vec4(primary ? t.primaryBorder : t.buttonBorder, primary ? 0.55f : 1.0f));
  ImGui::PushStyleColor(ImGuiCol_Text, Vec4(primary ? t.primaryText : t.buttonText));
  bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(5);
  return pressed;
}

void SectionLabel(const char *label) {
  const Palette &t = T();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  float h = S(16.0f);
  float avail = ImGui::GetContentRegionAvail().x;

  dl->AddRectFilled(ImVec2(p.x, p.y + S(3.0f)), ImVec2(p.x + S(3.0f), p.y + h - S(3.0f)), Col(t.accent), S(1.5f));
  ImVec2 ts = ImGui::CalcTextSize(label);
  dl->AddText(ImVec2(p.x + S(8.0f), p.y + (h - ts.y) * 0.5f), Col(t.textDim), label);

  float lx = p.x + S(8.0f) + ts.x + S(8.0f);
  if (lx < p.x + avail) {
    dl->AddLine(ImVec2(lx, p.y + h * 0.5f), ImVec2(p.x + avail, p.y + h * 0.5f), Col(t.line), 1.0f);
  }
  ImGui::Dummy(ImVec2(avail, h));
}

bool ToggleAt(const char *id, ImVec2 pos, bool *v) {
  ImGui::SetCursorPos(pos);
  ImGui::PushID(id);
  const Palette &t = T();
  const float w = S(32.0f);
  const float h = S(18.0f);
  bool clicked = ImGui::InvisibleButton("##sw", ImVec2(w, h));
  bool hovered = ImGui::IsItemHovered();
  if (clicked) *v = !*v;

  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImU32 bg = *v ? Col(t.toggleOn) : (hovered ? Col(t.toggleOffHover) : Col(t.toggleOff));
  dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, h * 0.5f);
  float r = h * 0.5f - S(2.5f);
  float cx = *v ? pos.x + w - h * 0.5f : pos.x + h * 0.5f;
  dl->AddCircleFilled(ImVec2(cx, pos.y + h * 0.5f), r, Col(t.toggleKnob), 24);
  ImGui::PopID();
  return clicked;
}

void IconChevron(ImDrawList *dl, ImVec2 c, bool up, ImU32 col, float th) {
  float a = S(4.2f);
  ImVec2 pts[3];
  if (up) {
    pts[0] = ImVec2(c.x - a, c.y + a * 0.45f);
    pts[1] = ImVec2(c.x, c.y - a * 0.55f);
    pts[2] = ImVec2(c.x + a, c.y + a * 0.45f);
  } else {
    pts[0] = ImVec2(c.x - a, c.y - a * 0.45f);
    pts[1] = ImVec2(c.x, c.y + a * 0.55f);
    pts[2] = ImVec2(c.x + a, c.y - a * 0.45f);
  }
  dl->AddPolyline(pts, 3, col, ImDrawFlags_None, th);
}

void IconClose(ImDrawList *dl, ImVec2 c, ImU32 col, float th) {
  float a = S(4.4f);
  dl->AddLine(ImVec2(c.x - a, c.y - a), ImVec2(c.x + a, c.y + a), col, th);
  dl->AddLine(ImVec2(c.x + a, c.y - a), ImVec2(c.x - a, c.y + a), col, th);
}

// 齿轮图标（主题设置）
void IconGear(ImDrawList *dl, ImVec2 c, ImU32 col, float r, float th) {
  dl->AddCircle(c, r * 0.50f, col, 20, th);
  for (int i = 0; i < 8; ++i) {
    float a = (float)i * 0.78539816f;
    float ca = cosf(a);
    float sa = sinf(a);
    dl->AddLine(ImVec2(c.x + ca * r * 0.62f, c.y + sa * r * 0.62f),
                ImVec2(c.x + ca * r * 1.02f, c.y + sa * r * 1.02f), col, th * 1.35f);
  }
}

// ---------------------------------------------------------------------------
// 容差输入：底层键盘钩子
// 说明：主键盘数字键在部分环境下会先被输入法或宿主（CorelDRAW）的快捷键/加速键截走，
// 导致 WM_CHAR 到不了本窗口，表现为“只有小键盘能输入”。这里在容差输入框激活时，
// 直接于底层键盘钩子中接管主键盘 0-9 和 “.”，绕开输入法与宿主消息循环，直接送入 ImGui。
// ---------------------------------------------------------------------------
LRESULT CALLBACK ToleranceKeyboardHook(int nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
    if (g_tolInputActive && g_open && g_hwnd && GetForegroundWindow() == g_hwnd &&
        ImGui::GetCurrentContext() != nullptr) {
      const KBDLLHOOKSTRUCT *kb = (const KBDLLHOOKSTRUCT *)lParam;
      const DWORD vk = kb->vkCode;
      const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
      const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
      const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
      if (!ctrl && !alt && !shift) {
        int ch = 0;
        if (vk >= '0' && vk <= '9') {
          ch = (int)vk;
        } else if (vk == VK_OEM_PERIOD) {
          ch = '.';
        }
        if (ch != 0) {
          ImGui::GetIO().AddInputCharacter((unsigned int)ch);
          return 1; // 吞掉按键：不再触发输入法或宿主快捷键
        }
      }
    }
  }
  return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
}

void UninstallKeyboardHook() {
  g_tolInputActive = false;
  if (g_kbHook) {
    UnhookWindowsHookEx(g_kbHook);
    g_kbHook = nullptr;
  }
}

void TriggerAction(int action) {
  if (g_actionCb) {
    g_actionCb(action, g_tol, g_debugMode);
  } else {
    LycpgUI_Log(LY_U8("未注册功能回调。"), LOG_WARN);
  }
}

// ---------------------------------------------------------------------------
// 界面构建
// ---------------------------------------------------------------------------
void BuildHeader(ImDrawList *dl, float W, float hdrH) {
  const Palette &t = T();
  // 顶部渐变背景与细分隔线
  dl->AddRectFilledMultiColor(ImVec2(0.0f, 0.0f), ImVec2(W, hdrH), Col(t.headerA), Col(t.headerB), Col(t.headerB),
                              Col(t.headerA));
  dl->AddLine(ImVec2(0.0f, hdrH - 0.5f), ImVec2(W, hdrH - 0.5f), Col(t.headerLine), 1.0f);

  // 几何 “L” 标志 / 优先显示 LYVBA.ico 图标纹理
  float logo = S(21.0f);
  ImVec2 lp(S(kPadX), (hdrH - logo) * 0.5f);
  if (g_iconSrv) {
    dl->AddImageRounded((ImTextureID)(intptr_t)g_iconSrv, lp, ImVec2(lp.x + logo, lp.y + logo), ImVec2(0.0f, 0.0f),
                        ImVec2(1.0f, 1.0f), IM_COL32_WHITE, S(4.0f));
  } else {
    dl->AddRectFilled(lp, ImVec2(lp.x + logo, lp.y + logo), Col(t.accent), S(7.0f));
    dl->AddRect(lp, ImVec2(lp.x + logo, lp.y + logo), Col(t.accentText, 0.75f), S(7.0f), 0, 1.0f);
    float barW = S(3.2f);
    float lx = lp.x + logo * 0.32f;
    float ly = lp.y + logo * 0.24f;
    float lh = logo * 0.53f;
    float lw = logo * 0.38f;
    dl->AddRectFilled(ImVec2(lx, ly), ImVec2(lx + barW, ly + lh), IM_COL32(255, 255, 255, 255), S(1.4f));
    dl->AddRectFilled(ImVec2(lx, ly + lh - barW), ImVec2(lx + lw, ly + lh), IM_COL32(255, 255, 255, 255), S(1.4f));
  }

  // 标题
  ImFont *font = ImGui::GetFont();
  float fs = ImGui::GetFontSize();
  const char *title = LY_U8("蘭雅 CPG 工具箱");
  ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, title);
  float tx = lp.x + logo + S(8.0f);
  dl->AddText(font, fs, ImVec2(tx, (hdrH - ts.y) * 0.5f), Col(t.text), title);

  // 右侧按钮尺寸（关闭 / 收起 / 主题）
  float bw = S(kHeaderBtnW);
  float bh = S(kHeaderBtnH);
  float gapB = S(3.0f);
  ImVec2 closePos(W - S(6.0f) - bw, (hdrH - bh) * 0.5f);
  ImVec2 colPos(closePos.x - bw - gapB, closePos.y);
  ImVec2 gearPos(colPos.x - bw - gapB, closePos.y);
  float rightReserve = (W - gearPos.x) + S(8.0f);

  // “ImGui” 小徽标
  const char *badge = LY_U8("ImGui");
  float bfs = fs * 0.70f;
  ImVec2 bs = font->CalcTextSizeA(bfs, FLT_MAX, 0.0f, badge);
  ImVec2 bp(tx + ts.x + S(8.0f), (hdrH - (bs.y + S(5.0f))) * 0.5f);
  ImVec2 bsz(bs.x + S(10.0f), bs.y + S(5.0f));
  if (bp.x + bsz.x < W - rightReserve) {
    dl->AddRectFilled(bp, ImVec2(bp.x + bsz.x, bp.y + bsz.y), Col(t.accent, 0.16f), bsz.y * 0.5f);
    dl->AddRect(bp, ImVec2(bp.x + bsz.x, bp.y + bsz.y), Col(t.accent, 0.45f), bsz.y * 0.5f, 0, 1.0f);
    dl->AddText(font, bfs, ImVec2(bp.x + S(5.0f), bp.y + S(2.5f)), Col(t.accentText), badge);
  }

  // 主题设置按钮（折叠时隐藏）
  if (!g_collapsed) {
    ImGui::SetCursorPos(gearPos);
    if (ImGui::InvisibleButton("##lycpg_theme_btn", ImVec2(bw, bh))) g_openThemePopup = true;
    bool hovGear = ImGui::IsItemHovered();
    if (hovGear) dl->AddRectFilled(gearPos, ImVec2(gearPos.x + bw, gearPos.y + bh), Col(t.headerBtnHover, 0.9f), S(6.0f));
    IconGear(dl, ImVec2(gearPos.x + bw * 0.5f, gearPos.y + bh * 0.5f),
             hovGear ? Col(t.headerBtnIconHover) : Col(t.textDim), S(6.2f), S(1.5f));
  }

  // 标题栏按钮：收起/展开、关闭
  ImGui::SetCursorPos(colPos);
  if (ImGui::InvisibleButton("##lycpg_collapse", ImVec2(bw, bh))) g_pendingCollapse = true;
  bool hovCol = ImGui::IsItemHovered();
  if (hovCol) dl->AddRectFilled(colPos, ImVec2(colPos.x + bw, colPos.y + bh), Col(t.headerBtnHover, 0.9f), S(6.0f));
  IconChevron(dl, ImVec2(colPos.x + bw * 0.5f, colPos.y + bh * 0.5f), !g_collapsed,
              hovCol ? Col(t.headerBtnIconHover) : Col(t.textDim), S(1.8f));

  ImGui::SetCursorPos(closePos);
  if (ImGui::InvisibleButton("##lycpg_close", ImVec2(bw, bh))) g_wantClose = true;
  bool hovClose = ImGui::IsItemHovered();
  if (hovClose) dl->AddRectFilled(closePos, ImVec2(closePos.x + bw, closePos.y + bh), Col(t.closeHover, 0.95f), S(6.0f));
  IconClose(dl, ImVec2(closePos.x + bw * 0.5f, closePos.y + bh * 0.5f),
            hovClose ? IM_COL32(255, 255, 255, 255) : Col(t.textDim), S(1.8f));
}

// 主题设置弹窗
void BuildThemePopup(float W, float hdrH) {
  if (g_openThemePopup) {
    ImGui::OpenPopup("##lycpg_theme_popup");
    g_openThemePopup = false;
  }
  if (g_collapsed) return;

  const Palette &t = T();
  const float popW = S(196.0f);
  ImGui::SetNextWindowPos(ImVec2(W - popW - S(4.0f), hdrH + S(4.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8.0f), S(8.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(4.0f), S(3.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(10.0f));
  ImGui::PushStyleColor(ImGuiCol_PopupBg, Vec4(t.popupBg, 0.99f));
  ImGui::PushStyleColor(ImGuiCol_Border, Vec4(t.accent, 0.40f));

  if (ImGui::BeginPopup("##lycpg_theme_popup")) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImGui::TextColored(Vec4(t.textDim), "%s", LY_U8("主题设置"));
    ImGui::Dummy(ImVec2(0.0f, S(1.0f)));

    const float rowW = S(180.0f);
    const float rowH = S(28.0f);
    for (int i = 0; i < kThemeCount; ++i) {
      const Palette &p = kThemes[i];
      ImGui::PushID(i);
      ImVec2 pos = ImGui::GetCursorScreenPos();
      bool clicked = ImGui::InvisibleButton("##theme_item", ImVec2(rowW, rowH));
      bool hovered = ImGui::IsItemHovered();
      bool sel = (i == g_themeIndex);

      if (sel) {
        dl->AddRectFilled(pos, ImVec2(pos.x + rowW, pos.y + rowH), Col(t.accent, 0.18f), S(7.0f));
        dl->AddRect(pos, ImVec2(pos.x + rowW, pos.y + rowH), Col(t.accent, 0.80f), S(7.0f), 0, 1.2f);
      } else if (hovered) {
        dl->AddRectFilled(pos, ImVec2(pos.x + rowW, pos.y + rowH), Col(t.buttonHover, 0.90f), S(7.0f));
      }

      // 迷你配色预览
      ImVec2 sp(pos.x + S(7.0f), pos.y + (rowH - S(18.0f)) * 0.5f);
      ImVec2 se(sp.x + S(36.0f), sp.y + S(18.0f));
      dl->AddRectFilled(sp, se, Col(p.windowBg), S(4.0f));
      dl->AddRectFilled(sp, ImVec2(se.x, sp.y + S(6.0f)), Col(p.headerA), S(4.0f), ImDrawFlags_RoundCornersTop);
      dl->AddCircleFilled(ImVec2(sp.x + S(9.0f), sp.y + S(12.0f)), S(2.3f), Col(p.primary), 12);
      dl->AddCircleFilled(ImVec2(sp.x + S(17.0f), sp.y + S(12.0f)), S(2.3f), Col(p.accent), 12);
      dl->AddCircleFilled(ImVec2(sp.x + S(25.0f), sp.y + S(12.0f)), S(2.3f), Col(p.logOkDot), 12);
      dl->AddRect(sp, se, Col(p.cardBorder), S(4.0f), 0, 1.0f);

      ImVec2 nts = ImGui::CalcTextSize(p.name);
      dl->AddText(ImVec2(sp.x + S(44.0f), pos.y + (rowH - nts.y) * 0.5f), Col(t.text), p.name);
      if (sel) {
        dl->AddCircleFilled(ImVec2(pos.x + rowW - S(11.0f), pos.y + rowH * 0.5f), S(2.8f), Col(t.accent), 16);
      }

      if (clicked && i != g_themeIndex) {
        g_themeIndex = i;
        ApplyThemeColors();
        SaveThemeSetting();
      }
      ImGui::PopID();
    }
    ImGui::EndPopup();
  }
  ImGui::PopStyleColor(2);
  ImGui::PopStyleVar(3);
}

void DrawSections() {
  const float s = g_scale;
  const float bh = S(kButtonH);
  const float gap = S(6.0f);

  float avail = ImGui::GetContentRegionAvail().x;
  float bw = (avail - gap) * 0.5f;

  // ---- 智能群组 ----
  SectionLabel(LY_U8("智能群组"));
  avail = ImGui::GetContentRegionAvail().x;
  bw = (avail - gap) * 0.5f;
  if (UIButton(LY_U8("异形群组"), ImVec2(bw, bh), true)) TriggerAction(ACT_BOUNDARY_GROUP);
  ImGui::SameLine(0.0f, gap);
  if (UIButton(LY_U8("方框智能群组"), ImVec2(bw, bh), true)) TriggerAction(ACT_BOX_GROUP);
  if (UIButton(LY_U8("边界画矩形"), ImVec2(avail, bh))) TriggerAction(ACT_DRAW_RECT);

  // ---- CQL 同属性选择 ----
  SectionLabel(LY_U8("CQL 同属性选择"));
  avail = ImGui::GetContentRegionAvail().x;
  bw = (avail - gap) * 0.5f;
  if (UIButton(LY_U8("CQL 轮廓色相同"), ImVec2(bw, bh))) TriggerAction(ACT_CQL_OUTLINE);
  ImGui::SameLine(0.0f, gap);
  if (UIButton(LY_U8("CQL 填充色相同"), ImVec2(bw, bh))) TriggerAction(ACT_CQL_FILL);
  if (UIButton(LY_U8("CQL 尺寸相同"), ImVec2(avail, bh))) TriggerAction(ACT_CQL_SIZE);

  // ---- 变换与复制 ----
  SectionLabel(LY_U8("变换与复制"));
  avail = ImGui::GetContentRegionAvail().x;
  bw = (avail - gap) * 0.5f;
  if (UIButton(LY_U8("批量镜像"), ImVec2(bw, bh))) TriggerAction(ACT_SHAPES_FLIP);
  ImGui::SameLine(0.0f, gap);
  if (UIButton(LY_U8("极速矩阵复制"), ImVec2(bw, bh))) TriggerAction(ACT_COPY_1K);

  // ---- AI 互通与文档 ----
  SectionLabel(LY_U8("AI 互通与文档"));
  avail = ImGui::GetContentRegionAvail().x;
  bw = (avail - gap) * 0.5f;
  if (UIButton(LY_U8("CDR 复制到 AI"), ImVec2(bw, bh))) TriggerAction(ACT_CDR_TO_AI);
  ImGui::SameLine(0.0f, gap);
  if (UIButton(LY_U8("AI 粘贴到 CDR"), ImVec2(bw, bh))) TriggerAction(ACT_AI_TO_CDR);
  if (UIButton(LY_U8("统一中英字体"), ImVec2(bw, bh))) TriggerAction(ACT_SET_FONT_CN);
  ImGui::SameLine(0.0f, gap);
  if (UIButton(LY_U8("保存 X4 CDR"), ImVec2(bw, bh))) TriggerAction(ACT_SAVE_X4);

  ImGui::Dummy(ImVec2(avail, S(2.0f)));
  (void)s;
}

void BuildLogPanel(float W, float H) {
  const Palette &t = T();
  const float s = g_scale;
  const float padX = S(kPadX);
  const float contentW = W - padX * 2.0f;
  const float headerH = S(kLogTitleH);
  const float padTop = S(kLogPadTop);
  const float gap = S(kLogGap);
  const float padBottom = S(kLogPadBottom);
  const float logH = S(kLogBoxH);
  const float sectionH = padTop + headerH + gap + logH + padBottom;
  const float top = H - sectionH;

  ImDrawList *dl = ImGui::GetWindowDrawList();
  dl->AddLine(ImVec2(padX, top), ImVec2(W - padX, top), Col(t.line), 1.0f);

  // 标题行 + 清空按钮
  ImGui::SetCursorPos(ImVec2(padX, top + padTop));
  ImGui::TextColored(Vec4(t.textDim), "%s", LY_U8("运行信息"));
  ImGui::SameLine();
  const char *clearLabel = LY_U8("清空");
  float clearW = ImGui::CalcTextSize(clearLabel).x + S(12.0f);
  ImGui::SetCursorPosX(W - padX - clearW);
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (ImGui::GetTextLineHeight() - (ImGui::GetFontSize() + S(2.0f))) * 0.5f);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Vec4(t.button));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, Vec4(t.buttonActive));
  ImGui::PushStyleColor(ImGuiCol_Text, Vec4(t.textDim));
  ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(6.0f), S(1.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  if (ImGui::Button(LY_U8("清空##lycpg_clear"), ImVec2(clearW, ImGui::GetFontSize() + S(2.0f)))) {
    g_log.clear();
    g_logScroll = false;
  }
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(5);

  // 日志框
  ImVec2 boxPos(padX, top + padTop + headerH + gap);
  ImGui::SetCursorPos(boxPos);
  ImGui::PushStyleColor(ImGuiCol_ChildBg, Vec4(t.cardBg));
  ImGui::PushStyleColor(ImGuiCol_Border, Vec4(t.cardBorder));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8.0f), S(6.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(7.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, S(2.0f)));
  if (ImGui::BeginChild("##lycpg_log", ImVec2(contentW, logH), ImGuiChildFlags_Borders, ImGuiWindowFlags_None)) {
    if (g_log.empty()) {
      ImGui::TextDisabled("%s", LY_U8("暂无信息"));
    } else {
      float lineH = ImGui::GetTextLineHeight();
      for (size_t i = 0; i < g_log.size(); ++i) {
        const LogEntry &e = g_log[i];
        ImU32 dot = Col(t.logInfoDot);
        ImVec4 textCol = Vec4(t.logInfoText);
        switch (e.level) {
        case LOG_SUCCESS:
          dot = Col(t.logOkDot);
          textCol = Vec4(t.logOkText);
          break;
        case LOG_WARN:
          dot = Col(t.logWarnDot);
          textCol = Vec4(t.logWarnText);
          break;
        case LOG_ERROR:
          dot = Col(t.logErrDot);
          textCol = Vec4(t.logErrText);
          break;
        default:
          break;
        }
        float wrapW = ImGui::GetContentRegionAvail().x;
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList *ldl = ImGui::GetWindowDrawList();
        ldl->AddCircleFilled(ImVec2(p.x + S(3.5f), p.y + lineH * 0.5f), S(2.5f), dot, 16);
        ImGui::Dummy(ImVec2(S(11.0f), lineH));
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::PushTextWrapPos(p.x + wrapW);
        ImGui::PushStyleColor(ImGuiCol_Text, textCol);
        std::string line = e.time + "  " + e.text;
        ImGui::TextUnformatted(line.c_str());
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
      }
      if (g_logScroll) {
        ImGui::SetScrollHereY(1.0f);
        g_logScroll = false;
      }
    }
  }
  ImGui::EndChild();
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(2);
}

void BuildUI() {
  const Palette &t = T();
  ImGuiIO &io = ImGui::GetIO();
  const float W = io.DisplaySize.x;
  const float H = io.DisplaySize.y;
  const float s = g_scale;
  const float hdrH = (float)HeaderHeightPx();

  ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
  ImGui::SetNextWindowSize(ImVec2(W, H));
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground |
                           ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::Begin("##lycpg_root", nullptr, flags);
  ImGui::PopStyleVar();

  ImDrawList *dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(W, H), Col(t.windowBg));
  BuildHeader(dl, W, hdrH);
  BuildThemePopup(W, hdrH);

  if (g_collapsed) {
    g_tolInputActive = false;
    ImGui::End();
    return;
  }

  const float padX = S(kPadX);
  const float contentW = W - padX * 2.0f;

  // ---- 顶部：容差 + 调试开关 ----
  float rowY = hdrH + S(8.0f);
  float frameH = ImGui::GetFrameHeight();
  ImGui::SetCursorPos(ImVec2(padX, rowY));
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(LY_U8("容差"));
  ImGui::SameLine(0.0f, S(5.0f));
  ImGui::SetNextItemWidth(S(72.0f));
  ImGui::InputDouble("##lycpg_tolerance", &g_tol, 0.0, 0.0, "%.2f",
                     ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
  g_tolInputActive = ImGui::IsItemActive();
  ImGui::SameLine(0.0f, S(4.0f));
  ImGui::AlignTextToFramePadding();
  ImGui::TextColored(Vec4(t.textDim), "mm");

  // 右侧调试开关
  const char *dbgLabel = LY_U8("调试保留边界");
  ImVec2 dls = ImGui::CalcTextSize(dbgLabel);
  float switchW = S(32.0f);
  float grpW = dls.x + S(6.0f) + switchW;
  float gx = W - padX - grpW;
  float cy = rowY + frameH * 0.5f;
  dl->AddText(ImVec2(gx, cy - dls.y * 0.5f), Col(t.textDim), dbgLabel);
  ToggleAt("lycpg_debug", ImVec2(gx + dls.x + S(6.0f), cy - S(9.0f)), &g_debugMode);

  // ---- 主体滚动区 ----
  const float headerH = S(kLogTitleH);
  const float logPadTop = S(kLogPadTop);
  const float logGap = S(kLogGap);
  const float logPadBottom = S(kLogPadBottom);
  const float logH = S(kLogBoxH);
  const float logSectionH = logPadTop + headerH + logGap + logH + logPadBottom;

  float bodyTop = rowY + frameH + S(8.0f);
  float bodyBottom = H - logSectionH;
  float bodyH = bodyBottom - bodyTop;

  if (bodyH > S(16.0f)) {
    ImGui::SetCursorPos(ImVec2(padX, bodyTop));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
    if (ImGui::BeginChild("##lycpg_body", ImVec2(contentW, bodyH), ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoBackground)) {
      DrawSections();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
  }

  BuildLogPanel(W, H);

  ImGui::End();
}

// ---------------------------------------------------------------------------
// 折叠 / 展开
// ---------------------------------------------------------------------------
void ApplyCollapse(bool collapse) {
  if (!g_open || !g_hwnd || collapse == g_collapsed) return;
  RECT rc;
  GetWindowRect(g_hwnd, &rc);
  int w = rc.right - rc.left;
  int h = rc.bottom - rc.top;
  if (collapse) {
    g_restoreW = w;
    g_restoreH = h;
    g_collapsed = true;
    int ch = HeaderHeightPx();
    SetWindowPos(g_hwnd, nullptr, 0, 0, w, ch, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  } else {
    g_collapsed = false;
    int hw = std::max(g_restoreW, ScaleI(kMinW));
    int hh = std::max(g_restoreH, ScaleI(kMinH));
    SetWindowPos(g_hwnd, nullptr, 0, 0, hw, hh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  }
}

// ---------------------------------------------------------------------------
// 窗口位置/尺寸持久化（沿用 window.dat：x, y, w, h, exp）
// ---------------------------------------------------------------------------
void SaveGeometry() {
  if (!g_hwnd || !IsWindow(g_hwnd)) return;
  RECT rc;
  GetWindowRect(g_hwnd, &rc);
  WinData d;
  d.x = (int)rc.left;
  d.y = (int)rc.top;
  if (g_collapsed) {
    d.w = g_restoreW;
    d.h = g_restoreH;
  } else {
    d.w = (int)(rc.right - rc.left);
    d.h = (int)(rc.bottom - rc.top);
  }
  d.exp = g_tol;
  saveWinData("window.dat", &d);
}

// ---------------------------------------------------------------------------
// Direct3D 11
// ---------------------------------------------------------------------------
bool CreateDeviceD3D(HWND hWnd) {
  DXGI_SWAP_CHAIN_DESC sd;
  ZeroMemory(&sd, sizeof(sd));
  sd.BufferCount = 2;
  sd.BufferDesc.Width = 0;
  sd.BufferDesc.Height = 0;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferDesc.RefreshRate.Numerator = 60;
  sd.BufferDesc.RefreshRate.Denominator = 1;
  sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hWnd;
  sd.SampleDesc.Count = 1;
  sd.SampleDesc.Quality = 0;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  UINT createDeviceFlags = 0;
  D3D_FEATURE_LEVEL featureLevel;
  const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
                                              featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device,
                                              &featureLevel, &g_context);
  if (res == DXGI_ERROR_UNSUPPORTED) {
    res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2,
                                        D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device, &featureLevel, &g_context);
  }
  if (res != S_OK) return false;

  IDXGIFactory *factory = nullptr;
  if (SUCCEEDED(g_swapChain->GetParent(IID_PPV_ARGS(&factory)))) {
    factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);
    factory->Release();
  }

  CreateRenderTarget();
  return g_rtv != nullptr;
}

void CreateRenderTarget() {
  if (!g_swapChain || !g_device) return;
  ID3D11Texture2D *backBuffer = nullptr;
  if (SUCCEEDED(g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) && backBuffer) {
    g_device->CreateRenderTargetView(backBuffer, nullptr, &g_rtv);
    backBuffer->Release();
  }
}

void CleanupRenderTarget() {
  if (g_rtv) {
    g_rtv->Release();
    g_rtv = nullptr;
  }
}

void CleanupDeviceD3D() {
  CleanupRenderTarget();
  if (g_swapChain) {
    g_swapChain->Release();
    g_swapChain = nullptr;
  }
  if (g_context) {
    g_context->Release();
    g_context = nullptr;
  }
  if (g_device) {
    g_device->Release();
    g_device = nullptr;
  }
}

// 将资源中的 LYVBA.ico 转为 D3D11 纹理（用于标题栏显示）
bool CreateIconTexture(int px) {
  if (g_iconSrv) {
    g_iconSrv->Release();
    g_iconSrv = nullptr;
  }
  if (!g_device || !g_hinst) return false;
  HICON hIcon =
      (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, px, px, LR_DEFAULTCOLOR);
  if (!hIcon) return false;

  bool ok = false;
  ICONINFO ii;
  ZeroMemory(&ii, sizeof(ii));
  if (GetIconInfo(hIcon, &ii) && ii.hbmColor) {
    BITMAP bm;
    ZeroMemory(&bm, sizeof(bm));
    if (GetObjectW(ii.hbmColor, sizeof(bm), &bm) && bm.bmWidth > 0 && bm.bmHeight > 0) {
      const int w = bm.bmWidth;
      const int h = bm.bmHeight;
      BITMAPINFOHEADER bi;
      ZeroMemory(&bi, sizeof(bi));
      bi.biSize = sizeof(bi);
      bi.biWidth = w;
      bi.biHeight = -h; // 自上而下
      bi.biPlanes = 1;
      bi.biBitCount = 32;
      bi.biCompression = BI_RGB;
      std::vector<unsigned char> bits((size_t)w * (size_t)h * 4, 0);
      HDC dc = GetDC(nullptr);
      int lines = GetDIBits(dc, ii.hbmColor, 0, (UINT)h, bits.data(), (BITMAPINFO *)&bi, DIB_RGB_COLORS);
      ReleaseDC(nullptr, dc);
      if (lines > 0) {
        // 若位图不含 alpha 通道（例如纯 RGB 图标），则视为完全不透明
        bool hasAlpha = false;
        for (size_t i = 3; i < bits.size(); i += 4) {
          if (bits[i] != 0) {
            hasAlpha = true;
            break;
          }
        }
        if (!hasAlpha) {
          for (size_t i = 3; i < bits.size(); i += 4) bits[i] = 255;
        }
        D3D11_TEXTURE2D_DESC td;
        ZeroMemory(&td, sizeof(td));
        td.Width = (UINT)w;
        td.Height = (UINT)h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_IMMUTABLE;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd;
        sd.pSysMem = bits.data();
        sd.SysMemPitch = (UINT)(w * 4);
        sd.SysMemSlicePitch = 0;
        ID3D11Texture2D *tex = nullptr;
        if (SUCCEEDED(g_device->CreateTexture2D(&td, &sd, &tex)) && tex) {
          D3D11_SHADER_RESOURCE_VIEW_DESC vd;
          ZeroMemory(&vd, sizeof(vd));
          vd.Format = td.Format;
          vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
          vd.Texture2D.MipLevels = 1;
          if (SUCCEEDED(g_device->CreateShaderResourceView(tex, &vd, &g_iconSrv))) {
            ok = (g_iconSrv != nullptr);
          }
          tex->Release();
        }
      }
    }
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
  }
  DestroyIcon(hIcon);
  return ok;
}

void ShutdownRendering() {
  UninstallKeyboardHook();
  if (g_win32Inited) {
    ImGui_ImplWin32_Shutdown();
    g_win32Inited = false;
  }
  if (g_dx11Inited) {
    ImGui_ImplDX11_Shutdown();
    g_dx11Inited = false;
  }
  if (g_iconSrv) {
    g_iconSrv->Release();
    g_iconSrv = nullptr;
  }
  if (ImGui::GetCurrentContext() != nullptr) {
    ImGui::DestroyContext();
  }
  CleanupDeviceD3D();
}

// ---------------------------------------------------------------------------
// 渲染帧
// ---------------------------------------------------------------------------
void RenderFrame() {
  if (!g_open || !g_hwnd || !g_device || !g_swapChain) return;
  if (g_inFrame) return;
  if (IsIconic(g_hwnd) || !IsWindowVisible(g_hwnd)) return;

  if (g_occluded) {
    if (g_swapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) return;
    g_occluded = false;
  }

  if (g_resizeW != 0 && g_resizeH != 0) {
    CleanupRenderTarget();
    g_swapChain->ResizeBuffers(0, g_resizeW, g_resizeH, DXGI_FORMAT_UNKNOWN, 0);
    g_resizeW = g_resizeH = 0;
    CreateRenderTarget();
    if (!g_rtv) return;
  }

  g_inFrame = true;

  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();
  BuildUI();
  ImGui::Render();

  const int bg = T().windowBg;
  const float clearColor[4] = {((bg >> 16) & 0xFF) / 255.0f, ((bg >> 8) & 0xFF) / 255.0f, (bg & 0xFF) / 255.0f, 1.0f};
  g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
  g_context->ClearRenderTargetView(g_rtv, clearColor);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

  HRESULT hr = g_swapChain->Present(1, 0);
  g_occluded = (hr == DXGI_STATUS_OCCLUDED);

  g_inFrame = false;

  // 帧结束后再处理窗口级操作，避免在构建 ImGui 帧的过程中销毁上下文
  if (g_pendingCollapse) {
    g_pendingCollapse = false;
    ApplyCollapse(!g_collapsed);
  }
  if (g_wantClose) {
    g_wantClose = false;
    LycpgUI_Close();
  }
}

// ---------------------------------------------------------------------------
// 定时器（激活/非激活不同帧率）
// ---------------------------------------------------------------------------
void SetRenderTimer(HWND hWnd, UINT ms) {
  if (!hWnd || !IsWindow(hWnd)) return;
  if (g_timerMs == ms) return;
  g_timerMs = ms;
  SetTimer(hWnd, kTimerRender, ms, nullptr);
}

// ---------------------------------------------------------------------------
// 窗口过程
// ---------------------------------------------------------------------------
LRESULT HitTest(HWND hwnd, LPARAM lParam) {
  POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
  ScreenToClient(hwnd, &pt);
  RECT rc;
  GetClientRect(hwnd, &rc);

  const int bw = ScaleI(6.0f);
  const bool L = pt.x < bw;
  const bool R = pt.x >= rc.right - bw;
  const bool T = pt.y < bw;
  const bool B = pt.y >= rc.bottom - bw;

  if (!g_collapsed) {
    if (T && L) return HTTOPLEFT;
    if (T && R) return HTTOPRIGHT;
    if (B && L) return HTBOTTOMLEFT;
    if (B && R) return HTBOTTOMRIGHT;
    if (L) return HTLEFT;
    if (R) return HTRIGHT;
    if (T) return HTTOP;
    if (B) return HTBOTTOM;
  } else {
    if (L) return HTLEFT;
    if (R) return HTRIGHT;
  }

  const int hdrH = HeaderHeightPx();
  if (pt.y < hdrH) {
    // 右侧三个按钮（主题设置、收起/展开、关闭）不参与标题栏拖动
    const int btnZone = ScaleI(kHeaderBtnW * 3.0f + 20.0f);
    if (pt.x < rc.right - btnZone) return HTCAPTION; // 标题栏空白处：原生拖动
  }
  return HTCLIENT;
}

LRESULT CALLBACK LycpgWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg == WM_KILLFOCUS) g_tolInputActive = false;
  if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return 1;

  switch (msg) {
  case WM_NCCALCSIZE:
    if (wParam == TRUE) return 0; // 去掉系统边框，客户区覆盖整个窗口
    break;

  case WM_NCHITTEST:
    return HitTest(hWnd, lParam);

  case WM_NCLBUTTONDBLCLK:
    return 0; // 禁止双击标题栏最大化

  case WM_GETMINMAXINFO: {
    MINMAXINFO *mmi = (MINMAXINFO *)lParam;
    DefWindowProcW(hWnd, WM_GETMINMAXINFO, 0, lParam);
    const int minW = ScaleI(kMinW);
    if (g_collapsed) {
      const int hdrH = HeaderHeightPx();
      mmi->ptMinTrackSize.x = minW;
      mmi->ptMinTrackSize.y = hdrH;
      mmi->ptMaxTrackSize.y = hdrH;
    } else {
      mmi->ptMinTrackSize.x = minW;
      mmi->ptMinTrackSize.y = ScaleI(kMinH);
    }
    return 0;
  }

  case WM_SYSCOMMAND:
    if ((wParam & 0xFFF0) == SC_MAXIMIZE) return 0;
    break;

  case WM_DPICHANGED:
    return 0;

  case WM_ERASEBKGND:
    return 1;

  case WM_PAINT: {
    PAINTSTRUCT ps;
    BeginPaint(hWnd, &ps);
    EndPaint(hWnd, &ps);
    return 0;
  }

  case WM_SIZE:
    g_resizeW = LOWORD(lParam);
    g_resizeH = HIWORD(lParam);
    return 0;

  case WM_EXITSIZEMOVE:
    if (g_open && !g_collapsed) SaveGeometry();
    return 0;

  case WM_ACTIVATE: {
    const bool active = (LOWORD(wParam) != WA_INACTIVE);
    // 本窗口只有数字输入，始终禁用输入法，避免中文输入法拦截主键盘数字键
    if (active) ImmAssociateContextEx(hWnd, nullptr, 0);
    else g_tolInputActive = false;
    if (g_open && hWnd == g_hwnd) SetRenderTimer(hWnd, active ? kTimerActiveMs : kTimerIdleMs);
    break;
  }

  case WM_TIMER:
    if (wParam == kTimerRender) {
      RenderFrame();
      return 0;
    }
    break;

  case WM_CLOSE:
    LycpgUI_Close();
    return 0;

  case WM_DESTROY:
    if (g_open && hWnd == g_hwnd) {
      // 窗口被系统或父窗口销毁（例如 CorelDRAW 退出）
      SaveGeometry();
      KillTimer(hWnd, kTimerRender);
      ShutdownRendering();
      g_open = false;
      g_hwnd = nullptr;
    }
    return 0;

  case WM_NCDESTROY:
    if (hWnd == g_hwnd) g_hwnd = nullptr;
    break;

  default:
    break;
  }
  return DefWindowProcW(hWnd, msg, wParam, lParam);
}

bool EnsureWindowClass() {
  static bool registered = false;
  if (registered) return true;

  WNDCLASSEXW wc;
  ZeroMemory(&wc, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.style = CS_DROPSHADOW;
  wc.lpfnWndProc = LycpgWndProc;
  wc.hInstance = g_hinst;
  wc.hIcon = (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
  wc.hIconSm = (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
  wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
  wc.lpszClassName = kClassName;

  if (!RegisterClassExW(&wc)) {
    if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
  }
  registered = true;
  return true;
}

} // namespace

// ---------------------------------------------------------------------------
// 对外接口
// ---------------------------------------------------------------------------
void LycpgUI_SetActionCallback(LycpgActionCallback cb) { g_actionCb = cb; }

bool LycpgUI_IsOpen() { return g_open && g_hwnd != nullptr && IsWindow(g_hwnd); }

void LycpgUI_Log(const char *utf8Text, int level) {
  if (!utf8Text || !*utf8Text) return;

  SYSTEMTIME st;
  GetLocalTime(&st);
  char tbuf[16];
  sprintf_s(tbuf, sizeof(tbuf), "%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);

  std::string s(utf8Text);
  size_t start = 0;
  while (start <= s.size()) {
    size_t pos = s.find('\n', start);
    std::string line = (pos == std::string::npos) ? s.substr(start) : s.substr(start, pos - start);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty()) {
      LogEntry e;
      e.time = tbuf;
      e.text = line;
      e.level = level;
      g_log.push_back(e);
      if (g_log.size() > 200) g_log.erase(g_log.begin());
    }
    if (pos == std::string::npos) break;
    start = pos + 1;
  }
  g_logScroll = true;
}

void LycpgUI_ReturnFocus() {
  if (g_open && g_owner && IsWindow(g_owner)) {
    ::SetFocus(g_owner);
  }
}

bool LycpgUI_Open(HWND hOwner, HINSTANCE hInstance) {
  if (g_open && g_hwnd && IsWindow(g_hwnd)) {
    ShowWindow(g_hwnd, SW_SHOW);
    SetForegroundWindow(g_hwnd);
    SetFocus(g_hwnd);
    return true;
  }
  if (g_open) LycpgUI_Close();

  static bool dpiAwareSet = false;
  if (!dpiAwareSet) {
    ImGui_ImplWin32_EnableDpiAwareness();
    dpiAwareSet = true;
  }

  g_hinst = hInstance ? hInstance : GetModuleHandleW(nullptr);
  g_owner = (hOwner && IsWindow(hOwner)) ? hOwner : nullptr;
  g_scale = ComputeScale(g_owner);

  if (!EnsureWindowClass()) return false;

  // 读取上次保存的窗口位置与容差
  WinData def;
  std::memset(&def, 0, sizeof(def));
  WinData saved = loadWinData("window.dat", def);

  RECT work = GetWorkArea(g_owner);
  const int workW = work.right - work.left;
  const int workH = work.bottom - work.top;
  const int defW = ScaleI(kDefaultW);
  const int defH = ScaleI(kDefaultH);

  // 旧版界面默认 420x610，升级到紧凑布局后忽略这一旧尺寸，直接采用新的紧凑默认尺寸
  const bool oldLayoutSize = (saved.w >= ScaleI(400.0f) && saved.h >= ScaleI(590.0f));
  int w = (!oldLayoutSize && saved.w >= ScaleI(kMinW)) ? saved.w : defW;
  int h = (!oldLayoutSize && saved.h >= ScaleI(kMinH)) ? saved.h : defH;
  w = std::min(w, std::max(ScaleI(kMinW), workW - ScaleI(24.0f)));
  h = std::min(h, std::max(ScaleI(kMinH), workH - ScaleI(24.0f)));

  int x = 0;
  int y = 0;
  bool posOk = false;
  if (saved.w > 0 && saved.h > 0) {
    RECT r = {saved.x, saved.y, saved.x + w, saved.y + h};
    RECT inter;
    if (IntersectRect(&inter, &r, &work)) {
      if ((inter.right - inter.left) >= ScaleI(140.0f) && (inter.bottom - inter.top) >= ScaleI(44.0f)) {
        x = saved.x;
        y = saved.y;
        posOk = true;
      }
    }
  }
  if (!posOk) {
    x = work.left + (workW - w) / 2;
    y = work.top + (workH - h) / 2;
  }
  // 保证窗口完整落在工作区内
  if (x + w > work.right) x = work.right - w;
  if (x < work.left) x = work.left;
  if (y + h > work.bottom) y = work.bottom - h;
  if (y < work.top) y = work.top;

  g_tol = saved.exp;
  if (!(g_tol > -1.0e6 && g_tol < 1.0e6)) g_tol = 0.0;
  g_debugMode = false;
  g_collapsed = false;
  g_restoreW = w;
  g_restoreH = h;
  g_pendingCollapse = false;
  g_wantClose = false;
  g_occluded = false;
  g_resizeW = 0;
  g_resizeH = 0;
  g_inFrame = false;
  g_timerMs = kTimerActiveMs;

  HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, kWindowTitle, WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN, x,
                              y, w, h, g_owner, nullptr, g_hinst, nullptr);
  if (!hwnd) return false;
  g_hwnd = hwnd;
  // 禁用本窗口的输入法（IME）：容差输入框只接受数字，主键盘数字键可直接输入，
  // 不再被中文输入法截走（此前只有小键盘数字能生效）。
  ImmAssociateContextEx(hwnd, nullptr, 0);

  if (!CreateDeviceD3D(hwnd)) {
    DestroyWindow(hwnd);
    g_hwnd = nullptr;
    return false;
  }
  CreateIconTexture(16);

  // 创建 ImGui 上下文
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.LogFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigDpiScaleFonts = true;
  io.ConfigDpiScaleViewports = false;
  io.ConfigWindowsMoveFromTitleBarOnly = true;

  g_themeIndex = LoadThemeSetting();
  g_openThemePopup = false;
  g_tolInputActive = false;
  SetupStyle();
  ImGui::GetStyle().FontScaleDpi = g_scale;
  LoadFonts(io);

  if (!ImGui_ImplWin32_Init(hwnd)) {
    ShutdownRendering();
    DestroyWindow(hwnd);
    g_hwnd = nullptr;
    return false;
  }
  g_win32Inited = true;

  if (!ImGui_ImplDX11_Init(g_device, g_context)) {
    ShutdownRendering();
    DestroyWindow(hwnd);
    g_hwnd = nullptr;
    return false;
  }
  g_dx11Inited = true;

  // 安装底层键盘钩子：容差输入框激活时接管主键盘数字键
  if (!g_kbHook) {
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, ToleranceKeyboardHook, g_hinst, 0);
  }

  if (g_log.empty()) {
    LycpgUI_Log(LY_U8("插件已就绪，选择物件后点击功能按钮。"), LOG_INFO);
  }

  g_open = true;
  g_logScroll = true;

  ShowWindow(hwnd, SW_SHOWNORMAL);
  UpdateWindow(hwnd);
  SetForegroundWindow(hwnd);
  SetFocus(hwnd);

  // 立即渲染首帧，随后由定时器驱动
  RenderFrame();
  if (g_open && g_hwnd) SetTimer(g_hwnd, kTimerRender, kTimerActiveMs, nullptr);

  return g_open;
}

void LycpgUI_Close() {
  if (!g_hwnd && !g_open) return;

  HWND hwnd = g_hwnd;
  if (hwnd && IsWindow(hwnd)) {
    SaveGeometry();
    KillTimer(hwnd, kTimerRender);
  }

  g_open = false;
  g_hwnd = nullptr;
  g_inFrame = false;
  g_pendingCollapse = false;
  g_wantClose = false;

  ShutdownRendering();

  if (hwnd && IsWindow(hwnd)) {
    DestroyWindow(hwnd);
  }
  g_owner = nullptr;
  g_collapsed = false;
}
