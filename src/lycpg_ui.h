#ifndef LYCPG_UI_H_INCLUDED
#define LYCPG_UI_H_INCLUDED

#include <windows.h>

// LYCPG 工具箱界面（Dear ImGui + Direct3D 11）
// 界面层与 CorelDRAW 自动化逻辑分离：
//   - lycpg_ui.cpp      负责窗口、渲染、交互和日志显示（不依赖 VGCore）
//   - lycpg_actions.cpp 负责把按钮动作分派到 CorelDRAW 自动化函数

enum LycpgAction {
  ACT_BOUNDARY_GROUP = 1, // 异形群组
  ACT_BOX_GROUP,          // 方框智能群组
  ACT_DRAW_RECT,          // 边界画矩形
  ACT_CQL_OUTLINE,        // CQL 轮廓色相同
  ACT_CQL_FILL,           // CQL 填充色相同
  ACT_CQL_SIZE,           // CQL 尺寸相同
  ACT_SHAPES_FLIP,        // 批量镜像
  ACT_CDR_TO_AI,          // CDR 复制到 AI
  ACT_AI_TO_CDR,          // AI 粘贴到 CDR
  ACT_COPY_1K,            // 极速矩阵复制
  ACT_SET_FONT_CN,        // 统一中英文字体
  ACT_SAVE_X4             // 保存 X4 CDR（调试中）
};

enum LycpgLogLevel {
  LOG_INFO = 0,
  LOG_SUCCESS = 1,
  LOG_WARN = 2,
  LOG_ERROR = 3
};

// action: LycpgAction，tolerance: 当前容差(mm)，debugMode: 调试保留边界
typedef void (*LycpgActionCallback)(int action, double tolerance, bool debugMode);

void LycpgUI_SetActionCallback(LycpgActionCallback cb);

// 打开（或激活）工具箱窗口。hOwner 为 CorelDRAW 主窗口，窗口会作为其附属窗口保持在其上方。
// hInstance 为插件模块句柄（用于加载图标资源）。必须在 GUI 线程调用。
bool LycpgUI_Open(HWND hOwner, HINSTANCE hInstance);
void LycpgUI_Close();
bool LycpgUI_IsOpen();

// 追加一条 UTF-8 日志（可包含换行），界面打开时会显示在“运行信息”面板。
void LycpgUI_Log(const char* utf8Text, int level = LOG_INFO);

// 把键盘焦点交还给 CorelDRAW 主窗口（保持原有操作习惯：执行完功能后可继续在画布上操作）。
void LycpgUI_ReturnFocus();

#endif // LYCPG_UI_H_INCLUDED
