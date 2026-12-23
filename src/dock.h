#pragma once
#include <commdlg.h>
void chooseApp(int i) {
  wchar_t name[32768] = {};
  OPENFILENAMEW dialog{sizeof(dialog)};
  dialog.hwndOwner = form;
  dialog.lpstrFilter = L"Приложения Windows\0*.exe\0\0";
  dialog.lpstrFile = name;
  dialog.nMaxFile = 32768;
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&dialog)) {
    P path(name);
    if (_wcsicmp(path.extension().c_str(), L".exe") || !path.is_absolute())
      return;
    auto bytes = path.u8string();
    apps[i] = string(bytes.begin(), bytes.end());
  }
}
HWND dock = nullptr;
LRESULT CALLBACK dockProc(HWND h, UINT u, WPARAM w, LPARAM l) {
  if (u == WM_MOUSEACTIVATE)
    return MA_NOACTIVATE;
  if (u == WM_SETCURSOR) {
    SetCursor(LoadCursor(nullptr, IDC_HAND));
    return TRUE;
  }
  if (u == WM_LBUTTONDBLCLK) {
    RECT r{};
    GetClientRect(h, &r);
    int i = iconAt(short(LOWORD(l)), short(HIWORD(l)), r.right, r.bottom);
    if (i < 0)
      return 0;
    P p(wide(apps[i]));
    error_code ec;
    if (p.is_absolute() && !_wcsicmp(p.extension().c_str(), L".exe") &&
        fs::is_regular_file(p, ec)) {
      if (INT_PTR(ShellExecuteW(nullptr, L"open", p.c_str(), nullptr,
                                p.parent_path().c_str(), SW_SHOW)) <= 32)
        error(L"Не удалось открыть приложение");
    } else {
      openForm();
      status = L"Выберите AI Dock и назначьте приложение через шестерёнку.";
      update();
    }
    return 0;
  }
  return DefWindowProc(h, u, w, l);
}
void hideDock() {
  if (dock)
    DestroyWindow(dock);
  dock = nullptr;
}
void syncDock() {
  if (!scene || scene->info.id != "launch" || preview || !window || gameOpen ||
      locked || sleeping || bench) {
    hideDock();
    return;
  }
  if (dock)
    return;
  int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
  HWND shellTop = GetAncestor(shell.icons, GA_ROOT);
  if (!shellTop)
    return;
  dock = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                         L"FW.Dock", L"", WS_POPUP, 0, 0, w, h, nullptr,
                         nullptr, inst, nullptr);
  if (!dock)
    return;
  auto region = CreateRectRgn(0, 0, 0, 0);
  double z = min(w / 1920., h / 1080.);
  for (int i = 0; i < 9; i++) {
    int x = int(w * .5 + (i % 3 - 1) * 252 * z),
        y = int(h * .5 + (i / 3 - 1) * 238 * z), r = int(z * 80);
    auto shape = CreateRoundRectRgn(x - r, y - r, x + r, y + r, r / 2, r / 2);
    CombineRgn(region, region, shape, RGN_OR);
    DeleteObject(shape);
  }
  if (!SetWindowRgn(dock, region, FALSE)) {
    DeleteObject(region);
    hideDock();
    return;
  }
  SetLayeredWindowAttributes(dock, 0, 1, LWA_ALPHA);
  auto above = GetWindow(shellTop, GW_HWNDPREV);
  if (above == dock)
    above = GetWindow(dock, GW_HWNDPREV);
  SetWindowPos(dock, above ? above : HWND_TOP, 0, 0, w, h,
               SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
