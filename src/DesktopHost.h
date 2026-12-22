#pragma once
#include "base.h"
namespace DesktopHost {
struct Shell {
  HWND prog = nullptr, icons = nullptr, parent = nullptr;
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
    if (w == s.prog && FindWindowExW(s.prog, nullptr, L"WorkerW", nullptr)) {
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
inline HWND attach(Shell s, HINSTANCE inst, int w, int h) {
  if (!IsWindow(s.parent) || !IsWindow(s.icons))
    return nullptr;
  auto old =
      SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(s.parent));
  if (!old)
    return nullptr;
  POINT origin{};
  BOOL ok = ScreenToClient(s.parent, &origin);
  HWND win =
      ok ? CreateWindowExW(
               WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
               L"FW.Frame", L"", WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS,
               origin.x, origin.y, w, h, s.parent, nullptr, inst, nullptr)
         : nullptr;
  if (win && (GetParent(win) != s.parent ||
              !SetWindowPos(win, s.raised ? s.icons : HWND_BOTTOM, origin.x,
                            origin.y, w, h, SWP_NOACTIVATE))) {
    DestroyWindow(win);
    win = nullptr;
  }
  SetThreadDpiAwarenessContext(old);
  return win;
}
inline bool fullscreen(HWND render) {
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
  RECT r;
  if (!GetClientRect(w, &r))
    return false;
  POINT p{};
  if (!ClientToScreen(w, &p))
    return false;
  return p.x <= 0 && p.y <= 0 &&
         p.x + r.right >= GetSystemMetrics(SM_CXSCREEN) &&
         p.y + r.bottom >= GetSystemMetrics(SM_CYSCREEN);
}
} // namespace DesktopHost
