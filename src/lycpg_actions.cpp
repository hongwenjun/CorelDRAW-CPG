// lycpg_actions.cpp - 把 ImGui 工具箱的动作分派到 CorelDRAW CPG 自动化函数
#include "cdrapi.h"
#include "cdrapp.h"
#include "lycpg_ui.h"

#include <exception>
#include <string>

extern corel *cdr;

#if defined(__cpp_char8_t)
#define LY_U8(s) reinterpret_cast<const char*>(u8##s)
#else
#define LY_U8(s) u8##s
#endif

namespace {

std::string WideToUtf8(const wchar_t *w) {
  if (!w || !*w) return std::string();
  int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return std::string();
  std::string out((size_t)(n - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, -1, &out[0], n, nullptr, nullptr);
  return out;
}

std::string AcpToUtf8(const char *s) {
  if (!s || !*s) return std::string();
  int n = MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
  if (n <= 1) return std::string();
  std::wstring w((size_t)n, L'\0');
  MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
  return WideToUtf8(w.c_str());
}

// infobuf 是 ANSI（GBK）文本，显示到 ImGui 前转成 UTF-8
void LogInfoBuf(int level) {
  std::string text = AcpToUtf8(infobuf);
  if (text.empty()) text = LY_U8("完成。");
  LycpgUI_Log(text.c_str(), level);
}

void OnLycpgAction(int action, double exp, bool debugMode) {
  debug_flg = debugMode; // “调试保留边界”开关，用于异形群组保留辅助边界

  if (!cdr) {
    LycpgUI_Log(LY_U8("未连接到 CorelDRAW 应用程序。"), LOG_ERROR);
    return;
  }

  try {
    switch (action) {
    case ACT_BOUNDARY_GROUP:
      run_BoundaryGroup(cdr);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_BOX_GROUP:
      AutoMakeSelection(cdr);
      Box_AutoGroup(cdr, exp);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_DRAW_RECT:
      AutoMakeSelection(cdr);
      BBox_DrawRectangle(cdr, exp);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_CQL_OUTLINE:
      cql_OutlineColor(cdr);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_CQL_FILL:
      cql_FillColor(cdr);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_CQL_SIZE:
      cql_SameSize(cdr, exp);
      LogInfoBuf(LOG_SUCCESS);
      break;

    case ACT_SHAPES_FLIP:
      Shapes_Filp(cdr);
      LycpgUI_Log(LY_U8("已对所选物件执行批量镜像（水平翻转）。"), LOG_SUCCESS);
      break;

    case ACT_CDR_TO_AI:
      CdrCopy_to_AdobeAI(cdr);
      LycpgUI_Log(LY_U8("已把 CorelDRAW 中选择的物件复制到剪贴板，请切换到 AI 软件粘贴。"), LOG_SUCCESS);
      break;

    case ACT_AI_TO_CDR:
      AdobeAI_Copy_ImportCdr(cdr);
      LycpgUI_Log(LY_U8("请先在 AI 软件选择物件并复制，再切换到 CorelDRAW 点击本功能。"), LOG_INFO);
      break;

    case ACT_COPY_1K:
      Copy_1K_Objects(cdr, exp);
      LycpgUI_Log(LY_U8("极速将选定对象复制1000次的工具"), LOG_SUCCESS);
      break;

    case ACT_SET_FONT_CN:
      setFontChinese(cdr);
      LycpgUI_Log(LY_U8("CorelDRAW CPG 统一中英文字体"), LOG_SUCCESS);
      break;

    case ACT_SAVE_X4:
      // 原 Win32 版此处仅提示，未真正调用 SaveAs_X4CDR，保持一致
      LycpgUI_Log(LY_U8("还在调试中，请期待; 只支持CorelDRAW 2020和之下版本保存CDRX4格式"), LOG_WARN);
      break;

    default:
      break;
    }
  } catch (_com_error &e) {
    _bstr_t desc = e.Description();
    std::string msg = LY_U8("CorelDRAW 错误: ");
    msg += WideToUtf8(static_cast<const wchar_t *>(desc));
    LycpgUI_Log(msg.c_str(), LOG_ERROR);
    try {
      EndOpt(cdr);
    } catch (...) {
    }
  } catch (const std::exception &e) {
    std::string msg = LY_U8("错误: ");
    msg += e.what();
    LycpgUI_Log(msg.c_str(), LOG_ERROR);
    try {
      EndOpt(cdr);
    } catch (...) {
    }
  } catch (...) {
    LycpgUI_Log(LY_U8("发生未知错误。"), LOG_ERROR);
    try {
      EndOpt(cdr);
    } catch (...) {
    }
  }

  // 与原对话框一致：执行完功能后把键盘焦点交还给 CorelDRAW，方便继续在画布上操作
  LycpgUI_ReturnFocus();
}

} // namespace

void LycpgActions_Register() { LycpgUI_SetActionCallback(OnLycpgAction); }
