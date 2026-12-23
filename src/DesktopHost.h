#pragma once
#include "base.h"
namespace DesktopHost {
struct Shell {
  HWND prog = nullptr, icons = nullptr, parent = nullptr, worker = nullptr;
  bool raised = false;
};
inline bool belongs(HWND h, DWORD pid) {
  DWORD id = 0;
  GetWindowThreadProcessId(h, &id);
  return id == pid && pid != 0;
}
inline Shell locate() {
  Shell s;
  s.prog = FindWindowW(L"Progman", nullptr);
  if (!s.prog)
    return {};
  DWORD pid = 0;
  GetWindowThreadProcessId(s.prog, &pid);
  if (!belongs(GetShellWindow(), pid))
    return {};
  DWORD_PTR result = 0;
  if (!SendMessageTimeoutW(s.prog, 0x052C, 13, 1, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                           800, &result))
    return {};
  for (HWND w = GetTopWindow(nullptr); w; w = GetWindow(w, GW_HWNDNEXT)) {
    if (!belongs(w, pid))
      continue;
    HWND v = FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
    if (!v || !belongs(v, pid))
      continue;
    s.icons = v;
    if (w == s.prog && (s.worker = FindWindowExW(w, nullptr, L"WorkerW", nullptr))) {
      if (!belongs(s.worker, pid))
        return {};
      s.raised = true;
      s.parent = s.prog;
    } else
      s.parent = FindWindowExW(nullptr, w, L"WorkerW", nullptr);
    if (!s.parent || !belongs(s.parent, pid) ||
        (!s.raised &&
         FindWindowExW(s.parent, nullptr, L"SHELLDLL_DefView", nullptr)))
      return {};
    return s;
  }
  return {};
}
inline BOOL CALLBACK findSecondary(HMONITOR monitor,HDC,LPRECT,LPARAM data){
 MONITORINFO info{sizeof(MONITORINFO)};
 if(GetMonitorInfoW(monitor,&info)&&!(info.dwFlags&MONITORINFOF_PRIMARY)){
   *reinterpret_cast<RECT*>(data)=info.rcMonitor;return FALSE;
 }
 return TRUE;
}
inline RECT secondary(){
 RECT r{};
 EnumDisplayMonitors(nullptr,nullptr,findSecondary,reinterpret_cast<LPARAM>(&r));
 return r;
}
inline HWND attach(Shell s, HINSTANCE inst, int w, int h,int x=0,int y=0) {
  if (!IsWindow(s.parent) || !IsWindow(s.icons))
    return nullptr;
  auto old =
      SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(s.parent));
  if (!old)
    return nullptr;
  POINT origin{x,y};
  BOOL ok = ScreenToClient(s.parent, &origin);
  HWND win =
      ok ? CreateWindowExW(
               WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW |
                   (s.raised ? WS_EX_LAYERED : 0),
               L"FW.Frame", L"", WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS,
               origin.x, origin.y, w, h, s.parent, nullptr, inst, nullptr)
         : nullptr;
  // Modern Progman has no backing bitmap. Give the child its own opaque
  // redirected surface for GDI and blt-model DXGI presentation.
  if (win && (GetParent(win) != s.parent ||
              (s.raised && !SetLayeredWindowAttributes(win, 0, 255, LWA_ALPHA)) ||
              !SetWindowPos(win, s.raised ? s.icons : HWND_BOTTOM, origin.x,
                            origin.y, w, h, SWP_NOACTIVATE))) {
    DestroyWindow(win);
    win = nullptr;
  }
  SetThreadDpiAwarenessContext(old);
  return win;
}
inline bool before(HWND first, HWND second) {
  HWND h = first;
  for (int i = 0; h && i < 2048; ++i) {
    h = GetWindow(h, GW_HWNDNEXT);
    if (h == second && h)
      return true;
  }
  return false;
}
inline bool valid(const Shell &s, HWND win) {
  if (!IsWindow(win) || !IsWindowVisible(win) || GetParent(win) != s.parent ||
      !IsWindow(s.icons) || !IsWindow(s.prog))
    return false;
  if (!s.raised)
    return before(GetParent(s.icons), s.parent);
  BYTE alpha = 0;
  DWORD flags = 0;
  return GetParent(s.icons) == s.prog && GetParent(s.worker) == s.prog &&
         GetLayeredWindowAttributes(win, nullptr, &alpha, &flags) &&
         (flags & LWA_ALPHA) && alpha == 255 &&
         before(s.icons, win) && before(win, s.worker);
}
inline bool show(const Shell &s, HWND win) {
  return SetWindowPos(win, s.raised ? s.icons : HWND_TOP, 0, 0, 0, 0,
                      SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW)
         && valid(s, win);
}
inline bool covered(HWND wallpaper){
 MONITORINFO info{sizeof(MONITORINFO)};
 if(!GetMonitorInfoW(MonitorFromWindow(wallpaper,MONITOR_DEFAULTTONEAREST),&info))return false;
 RECT area=info.rcWork;
 for(HWND h=GetTopWindow(nullptr);h;h=GetWindow(h,GW_HWNDNEXT)){
   if(!IsWindowVisible(h)||IsIconic(h)||h==GetShellWindow()||(GetWindowLongPtr(h,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))continue;
   RECT r{}; if(!GetWindowRect(h,&r)||r.left>area.left+3||r.top>area.top+3||r.right<area.right-3||r.bottom<area.bottom-3)continue;
   wchar_t name[80]{};GetClassNameW(h,name,80);
   if(!wcscmp(name,L"WorkerW")||!wcscmp(name,L"Progman"))continue;
   DWORD cloaked=0;DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloaked,sizeof cloaked);
   if(!cloaked)return true;
 }
 return false;
}
inline bool appActive(HWND render,HWND mirror=nullptr) {
  if(mirror)return covered(render)&&covered(mirror);
  HWND w = GetForegroundWindow();
  if (!w || w == render || w == GetShellWindow() || IsIconic(w) ||
      !IsWindowVisible(w))
    return false;
  DWORD pid;
  GetWindowThreadProcessId(w, &pid);
  if (pid == GetCurrentProcessId())
    return false;
  wchar_t name[100] = {};
  GetClassName(w, name, 100);
  if (!wcscmp(name, L"Progman") || !wcscmp(name, L"WorkerW") ||
      !wcscmp(name, L"Shell_TrayWnd"))
    return false;
  return wcscmp(name,L"Shell_SecondaryTrayWnd") != 0;
}
} // namespace DesktopHost
