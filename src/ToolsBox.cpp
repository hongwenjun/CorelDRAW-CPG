#include "cdrapi.h"
#include "cdrapp.h"
#include "lycpg_ui.h"
#include <stdio.h>
#include <windows.h>
#include <wtypes.h>

corel *cdr = NULL;
static HINSTANCE g_hResource = NULL;
bool debug_flg = false; // 调试->高级模式（保留异形群组辅助边界）
char infobuf[256] = {0}; // 最近一次功能的提示信息（ANSI）

// 由 lycpg_actions.cpp 提供：注册 ImGui 工具箱按钮动作回调
void LycpgActions_Register();

BOOL APIENTRY DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
  if (fdwReason == DLL_PROCESS_ATTACH) {
    g_hResource = (HINSTANCE)hinstDLL;
  }
  return TRUE;
}

class ToolsBoxPlugin : public VGCore::IVGAppPlugin {
private:
  volatile ULONG m_ulRefCount;
  long m_lCookie;

public:
  ToolsBoxPlugin();
  VGCore::IVGApplication *m_pApp;
  void OpenToolsBox();

  // IUnknown
public:
  STDMETHOD(QueryInterface)(REFIID riid, void **ppvObject);
  STDMETHOD_(ULONG, AddRef)(void) { return ++m_ulRefCount; }
  STDMETHOD_(ULONG, Release)(void) {
    ULONG ulCount = --m_ulRefCount;
    if (ulCount == 0) {
      delete this;
    }
    return ulCount;
  }

  // IDispatch
public:
  STDMETHOD(GetTypeInfoCount)(UINT *pctinfo) { return E_NOTIMPL; }
  STDMETHOD(GetTypeInfo)(UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo) {
    return E_NOTIMPL;
  }
  STDMETHOD(GetIDsOfNames)
  (REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId) {
    return E_NOTIMPL;
  }
  STDMETHOD(Invoke)
  (DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr);

  // IVGAppPlugin
public:
  STDMETHOD(raw_OnLoad)(VGCore::IVGApplication *Application);
  STDMETHOD(raw_StartSession)();
  STDMETHOD(raw_StopSession)();
  STDMETHOD(raw_OnUnload)();
};

ToolsBoxPlugin::ToolsBoxPlugin() {
  m_pApp = NULL;
  m_lCookie = 0;
  m_ulRefCount = 1;
}

STDMETHODIMP ToolsBoxPlugin::QueryInterface(REFIID riid, void **ppvObject) {
  HRESULT hr = S_OK;
  m_ulRefCount++;
  if (riid == IID_IUnknown) {
    *ppvObject = (IUnknown *)this;
  } else if (riid == IID_IDispatch) {
    *ppvObject = (IDispatch *)this;
  } else if (riid == __uuidof(VGCore::IVGAppPlugin)) {
    *ppvObject = (VGCore::IVGAppPlugin *)this;
  } else {
    m_ulRefCount--;
    hr = E_NOINTERFACE;
  }
  return hr;
}

STDMETHODIMP ToolsBoxPlugin::Invoke(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr) {
  switch (dispIdMember) {

  case 0x0014: // DISPID_APP_ONPLUGINCMD
    if (pDispParams != NULL && pDispParams->cArgs == 1) {
      _bstr_t strCmd(pDispParams->rgvarg[0].bstrVal);
      if (strCmd == _bstr_t("OpenToolsBox")) {
        OpenToolsBox();
      }
    }
    break;

  case 0x0015: // DISPID_APP_ONPLUGINCMDSTATE
    if (pDispParams != NULL && pDispParams->cArgs == 3) {
      _bstr_t strCmd(pDispParams->rgvarg[2].bstrVal);
      if (strCmd == _bstr_t("OpenToolsBox")) {
        *pDispParams->rgvarg[1].pboolVal = VARIANT_TRUE;
      }
    }
    break;
  }
  return S_OK;
}

STDMETHODIMP ToolsBoxPlugin::raw_OnLoad(VGCore::IVGApplication *Application) {
  m_pApp = Application;
  if (m_pApp) {
    m_pApp->AddRef();
  }
  return S_OK;
}

ToolsBoxPlugin *lycpg = nullptr;
STDMETHODIMP ToolsBoxPlugin::raw_StartSession() {
  // 接口转交给cdr
  cdr = m_pApp;
  lycpg = this;
  LycpgActions_Register();

  auto cmdbars = m_pApp->CommandBars;

  try { // 尝试获取指定的CommandBar
    auto pBar = cmdbars->Item[_bstr_t("LYCPG")];
    pBar->Visible = TRUE;
  } catch (...) { // 如果不存在则创建
    auto pBar = cmdbars->Add(_bstr_t("LYCPG"), VGCore::cuiBarFloating, VARIANT_FALSE);
    pBar->Visible = TRUE;
  }

  try {
    m_pApp->AddPluginCommand(_bstr_t("OpenToolsBox"), _bstr_t("Tools Box"), _bstr_t("蘭雅CPG插件"));

    VGCore::ICUIControlPtr ctl = m_pApp->CommandBars->Item[_bstr_t("LYCPG")]->Controls->AddCustomButton(VGCore::cdrCmdCategoryPlugins, _bstr_t("OpenToolsBox"), 1, VARIANT_FALSE);
    ctl->SetIcon2(_bstr_t("guid://d2fdc0d9-09f8-4948-944c-4297395c05b7"));
    m_lCookie = m_pApp->AdviseEvents(this);
  } catch (_com_error &e) {
    MessageBox(NULL, e.Description(), _bstr_t("Error"), MB_ICONSTOP);
  }
  return S_OK;
}

STDMETHODIMP ToolsBoxPlugin::raw_StopSession() {
  LycpgUI_Close();
  try {
    m_pApp->UnadviseEvents(m_lCookie);
    m_pApp->RemovePluginCommand(_bstr_t("OpenToolsBox"));
  } catch (_com_error &e) {
    MessageBox(NULL, e.Description(), _bstr_t("Error"), MB_ICONSTOP);
  }
  return S_OK;
}

STDMETHODIMP ToolsBoxPlugin::raw_OnUnload() {
  LycpgUI_Close();
  if (m_pApp) {
    m_pApp->Release();
    m_pApp = NULL;
  }
  return S_OK;
}

void ToolsBoxPlugin::OpenToolsBox() {
  if (!m_pApp) return;
  m_pApp->StartupMode = VGCore::cdrStartupDoNothing;

  intptr_t nHandle = m_pApp->AppWindow->Handle;
  HWND hAppWnd = reinterpret_cast<HWND>(nHandle);

  // ImGui + Direct3D 11 工具箱窗口（附属窗口，非模态，不阻塞 CorelDRAW 消息循环）
  LycpgActions_Register();
  if (!LycpgUI_Open(hAppWnd, g_hResource)) {
    MessageBoxW(hAppWnd, L"无法初始化 ImGui 工具箱窗口（Direct3D 11 设备创建失败）。", L"蘭雅 CPG 工具箱",
                MB_ICONERROR);
  }
}

extern "C" __declspec(dllexport) DWORD APIENTRY AttachPlugin(VGCore::IVGAppPlugin **ppIPlugin) {
  *ppIPlugin = new ToolsBoxPlugin;
  return 0x100;
}

void open_lycpg() {
  if (lycpg) {
    lycpg->OpenToolsBox(); // 使用类的实例调用成员函数
  }
}
