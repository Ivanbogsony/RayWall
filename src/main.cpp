#include "DesktopHost.h"
#include "render.h"
#include <dbt.h>
#include <iomanip>
#include <shobjidl.h>
#include <sstream>
HINSTANCE inst;
HWND ctrl, form, window;
UINT taskbar, showMsg;
NOTIFYICONDATAW tray{};
unique_ptr<GPU> gpu;
unique_ptr<Scene> scene;
vector<Manifest> library;
P exe, settings, logfile;
bool bench = false, stress = false, preview = false, paused = false,
     locked = false, dark = false, sleeping = false, full = false,
     rebuild = false, shown = false, dirty = false, quit = false,
     registered = false;
int phaseNo = 0, stage = 0, secLimit = 0, selection = 0;
double start, anim = 0, last = 0, nextFrame = 0, fps = 0, lastStats = 0,
              lastRetry = 0;
unsigned frames = 0;
uint64_t total = 0;
wstring status = L"Выберите фон и нажмите «Применить»";
DesktopHost::Shell shell;
ofstream stats;
const wchar_t *qualityText[] = {L"Экономичный", L"Сбалансированный",
                                L"Плавный"};
const wchar_t *activityText[] = {L"Спокойный", L"Обычный", L"Игривый"};
bool stopped() {
  return paused || locked || dark || sleeping ||
         (cfg.automatic && full && !preview) ||
         (preview && window && IsIconic(window));
}
int rate() { return min(cfg.cap, array<int, 3>{24, 30, 60}[cfg.quality]); }
void logText(wstring msg) {
  try {
    if (fs::exists(logfile) && fs::file_size(logfile) > 131072)
      fs::remove(logfile);
    ofstream f(logfile, ios::app);
    int n = WideCharToMultiByte(CP_UTF8, 0, msg.data(), int(msg.size()), 0, 0,
                                0, 0);
    string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, msg.data(), int(msg.size()), s.data(), n, 0,
                        0);
    f << time(nullptr) << " " << s << "\n";
  } catch (...) {
  }
}
void update() {
  if (form)
    InvalidateRect(form, nullptr, FALSE);
}
void error(wstring msg) {
  logText(msg);
  status = msg;
  update();
  if (!bench) {
    if (form)
      MessageBoxW(form, msg.c_str(), L"FrostWall", MB_ICONWARNING);
    else {
      tray.uFlags = NIF_INFO;
      lstrcpynW(tray.szInfo, msg.c_str(), 255);
      lstrcpyW(tray.szInfoTitle, L"FrostWall");
      tray.dwInfoFlags = NIIF_WARNING;
      Shell_NotifyIcon(NIM_MODIFY, &tray);
    }
  }
}
void save() {
  P tmp = root / "settings.new";
  ofstream out(tmp, ios::binary);
  out << J(cfg).dump(2);
  out.close();
  if (!out || !MoveFileExW(tmp.c_str(), settings.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    logText(L"Не удалось сохранить настройки");
}
void readSettings() {
  try {
    auto j = readJ(settings, 32768);
    auto c = j.get<Settings>();
    if (safe(c.id) && c.quality >= 0 && c.quality <= 2 && c.activity >= 0 &&
        c.activity <= 2 && (c.cap == 24 || c.cap == 30 || c.cap == 60)) {
      for (int v : {c.wind, c.motion, c.light, c.warm, c.flicker, c.snow})
        if (v < 0 || v > 200)
          return;
      cfg = c;
    }
  } catch (...) {
  }
}
void libraryScan() {
  library.clear();
  for (auto base : {home / L"scenes", root / L"wallpapers"}) {
    error_code ec;
    for (auto &f : fs::directory_iterator(base, ec)) {
      if (library.size() >= 128)
        break;
      try {
        if (f.is_directory() && plain(f.path())) {
          auto m = manifest(f.path());
          if (f.path().filename() != P(m.id))
            continue;
          if (none_of(library.begin(), library.end(),
                      [&](auto &x) { return x.id == m.id; }))
            library.push_back(m);
        }
      } catch (...) {
      }
    }
  }
  check(!library.empty(), "Не найдена папка scenes с обоями рядом с EXE");
  selection = 0;
  for (int i = 0; i < int(library.size()); i++)
    if (library[i].id == cfg.id)
      selection = i;
}
void releaseFrame() {
  scene.reset();
  gpu.reset();
  if (window && IsWindow(window))
    DestroyWindow(window);
  window = nullptr;
  preview = false;
  dirty = false;
  fps = 0;
}
void diagnostic() {
  if (!bench || !stats)
    return;
  PROCESS_MEMORY_COUNTERS_EX p = {};
  GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&p,
                       sizeof p);
  stats << fixed << setprecision(3) << now() - start << ',' << phaseNo << ','
        << p.WorkingSetSize << ',' << p.PrivateUsage << ','
        << p.PeakWorkingSetSize << ',' << p.PeakPagefileUsage << ',' << total
        << ',' << fps << ',' << stopped() << ',' << !!form << ',' << !!window
        << ',' << preview << ',' << cfg.quality << ',' << cfg.id << endl;
}
void frame(bool initial = false) {
  double tm = now();
  if (!initial)
    anim += clamp(tm - last, 0., .08) * cfg.motion * .01;
  last = tm;
  Painter p{*gpu, *scene, anim};
  p.frame();
  total++;
  frames++;
  dirty = false;
}
int current() {
  for (int i = 0; i < int(library.size()); ++i)
    if (cfg.id == library[i].id)
      return i;
  return 0;
}
bool play(int index, bool asPreview = false) {
  auto m = library.at(index);
  try {
    if (!window || !IsWindow(window) || asPreview != preview || rebuild) {
      releaseFrame();
      rebuild = false;
      int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
      if (!asPreview) {
        shell = DesktopHost::locate();
        window = DesktopHost::attach(shell, inst, w, h);
        logText(L"DesktopHost " + to_wstring((uintptr_t)shell.parent) +
                L" icons " + to_wstring((uintptr_t)shell.icons) + L" raised " +
                to_wstring(shell.raised) + L" size " + to_wstring(w) + L"x" +
                to_wstring(h));
        check(window,
              "Explorer: не удалось разместить обои. Откройте «Просмотр».");
      } else {
        w = min(1000, w * 3 / 4);
        h = w * 9 / 16;
        RECT r{0, 0, w, h};
        AdjustWindowRect(
            &r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
            FALSE);
        window = CreateWindowExW(
            0, L"FW.Frame", L"FrostWall   •   Предпросмотр",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
            CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, 0,
            0, inst, 0);
        check(window, "Нет окна просмотра");
      }
      preview = asPreview;
      diagnostic();
      gpu = make_unique<GPU>(window, w, h);
      diagnostic();
      logText(L"GPU " + gpu->adapter);
    }
    auto tmp = make_unique<Scene>(m.dir, gpu.get());
    scene = move(tmp);
    diagnostic();
    anim = 0;
    frame(true);
    ShowWindow(window, preview ? SW_SHOW : SW_SHOWNOACTIVATE);
    if(bench&&!preview){
      bool above=false;
      HWND top=shell.raised?window:shell.parent;
      for(HWND v=GetWindow(top,GW_HWNDPREV);v;v=GetWindow(v,GW_HWNDPREV))if(v==(shell.raised?shell.icons:GetParent(shell.icons)))above=true;
      logText(L"Desktop Z check "+to_wstring(above)+L" visible "+to_wstring(IsWindowVisible(window))+L" disabled "+to_wstring(!IsWindowEnabled(window)));
      if(gpu->cpu&&secLimit<30&&phaseNo==1){
       auto&s=*gpu->cpu;BITMAPFILEHEADER f{};f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(BITMAPINFOHEADER);f.bfSize=f.bfOffBits+DWORD(s.screen.size()*4);
       ofstream shot(root/"frame.bmp",ios::binary);shot.write((char*)&f,sizeof f);shot.write((char*)&s.bmi.bmiHeader,sizeof(BITMAPINFOHEADER));shot.write((char*)s.screen.data(),s.screen.size()*4);}
    }
    if (!preview) {
      cfg.id = m.id;
      cfg.applied = true;
      save();
    }
    status = preview ? L"Предпросмотр  •  закройте для возврата"
                     : L"На рабочем столе  •  " + wide(m.title);
    nextFrame = now() + 1. / rate();
    update();
    return true;
  } catch (exception &e) {
    if (!scene)
      releaseFrame();
    error(wide(e.what()));
    return false;
  }
}
void refreshList();
bool importFolder(P folder) {
  P stageDir;
  try {
    check(library.size() < 128, "Библиотека заполнена");
    auto m = manifest(folder);
    P dest = root / L"wallpapers" / m.id;
    check(!fs::exists(dest) && !fs::exists(home / L"scenes" / m.id),
          "Такой id уже есть. Для новой версии задайте другой id.");
    auto valid = make_unique<Scene>(folder, nullptr);
    stageDir = root / L"cache" / (L"import-" + to_wstring(GetTickCount64()));
    check(fs::create_directory(stageDir), "Не создан временный каталог");
    fs::create_directory(stageDir / "assets");
    for (auto f : {"manifest.json", "scene.json"})
      fs::copy_file(folder / f, stageDir / f);
    if (!m.preview.empty()) {
      int count = 0;
      Tex tex;
      Image(folder / "preview.png", 640, count).upload(nullptr, tex);
      fs::copy_file(folder / "preview.png", stageDir / "preview.png");
    }
    for (auto &[f, t] : valid->textures)
      fs::copy_file(folder / f, stageDir / f);
    if (plain(folder / "README.txt") &&
        fs::file_size(folder / "README.txt") <= 65536)
      fs::copy_file(folder / "README.txt", stageDir / "README.txt");
    Scene verified(stageDir, nullptr);
    check(verified.info.id == m.id, "Изменился id при копировании");
    fs::rename(stageDir, dest);
    stageDir.clear();
    libraryScan();
    for (int i = 0; i < int(library.size()); i++)
      if (library[i].id == m.id)
        selection = i;
    status = L"Добавлено  •  " + wide(m.title) + L"   —   нажмите «Применить»";
    refreshList();
    return true;
  } catch (const exception &e) {
    if (!stageDir.empty()) {
      error_code ec;
      fs::remove_all(stageDir, ec);
    }
    error(L"Импорт отклонён. " + wide(e.what()));
    return false;
  }
}
void chooseFolder() {
  ComPtr<IFileOpenDialog> p;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&p)))) {
    error(L"Диалог недоступен. Перетащите папку в окно.");
    return;
  }
  p->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                FOS_DONTADDTORECENT);
  p->SetTitle(L"Папка с manifest.json и scene.json");
  if (SUCCEEDED(p->Show(form))) {
    ComPtr<IShellItem> f;
    PWSTR path = nullptr;
    if (SUCCEEDED(p->GetResult(&f)) &&
        SUCCEEDED(f->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
      P d(path);
      CoTaskMemFree(path);
      importFolder(d);
    }
  }
}
void toggle() {
  paused = !paused;
  last = now();
  update();
}
void installTray() {
  tray.cbSize = sizeof tray;
  tray.hWnd = ctrl;
  tray.uID = 1;
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  tray.uCallbackMessage = WM_APP + 10;
  tray.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  lstrcpyW(tray.szTip, L"FrostWall  •  Живые обои");
  registered = Shell_NotifyIcon(NIM_ADD, &tray);
  if (!registered)
    registered = Shell_NotifyIcon(NIM_MODIFY, &tray);
}
void openForm();
void menu() {
  auto h = CreatePopupMenu(), list = CreatePopupMenu();
  AppendMenu(h, 0, 1, L"Открыть настройки");
  AppendMenu(h, 0, 2, paused ? L"Продолжить" : L"Пауза");
  for (int i = 0; i < int(library.size()); i++)
    AppendMenu(list, cfg.id == library[i].id && cfg.applied ? MF_CHECKED : 0,
               100 + i, wide(library[i].title).c_str());
  AppendMenu(h, MF_POPUP, (UINT_PTR)list, L"Выбрать фон");
  AppendMenu(h, 0, 4, L"Отключить обои");
  AppendMenu(h, MF_SEPARATOR, 0, 0);
  AppendMenu(h, 0, 3, L"Выйти");
  POINT p;
  GetCursorPos(&p);
  SetForegroundWindow(ctrl);
  int r = TrackPopupMenu(h, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, ctrl,
                         nullptr);
  DestroyMenu(h);
  PostMessage(ctrl, WM_NULL, 0, 0);
  if (r == 1)
    openForm();
  if (r == 2)
    toggle();
  if (r == 3)
    quit = true;
  if (r == 4) {
    releaseFrame();
    cfg.applied = false;
    save();
    status = L"Обои отключены";
    update();
  }
  if (r >= 100) {
    selection = r - 100;
    play(selection);
    refreshList();
  }
}
#include "ui.h"
LRESULT CALLBACK surface(HWND h, UINT u, WPARAM w, LPARAM l) {
  if (u == WM_NCHITTEST && !(GetWindowLongPtr(h, GWL_STYLE) & WS_CAPTION))
    return HTTRANSPARENT;
  if (u == WM_MOUSEACTIVATE && !preview)
    return MA_NOACTIVATE;
  if (u == WM_ERASEBKGND)
    return 1;
  if (u == WM_CLOSE) {
    if (h == window && preview)
      PostMessage(ctrl, WM_APP + 4, 0, 0);
    return 0;
  }
  return DefWindowProc(h, u, w, l);
}
LRESULT CALLBACK control(HWND h, UINT u, WPARAM w, LPARAM l) {
  if (u == taskbar && taskbar) {
    installTray();
    rebuild = true;
    return 0;
  }
  if (u == showMsg && showMsg) {
    openForm();
    return 0;
  }
  switch (u) {
  case WM_APP + 10:
    if (l == WM_RBUTTONUP)
      menu();
    else if (l == WM_LBUTTONUP)
      openForm();
    return 0;
  case WM_APP + 4:
    releaseFrame();
    if (cfg.applied)
      play(current());
    else {
      status = L"Обои отключены";
      update();
    }
    return 0;
  case WM_DISPLAYCHANGE:
  case WM_DPICHANGED:
    rebuild = true;
    return 0;
  case WM_WTSSESSION_CHANGE:
    if (w == WTS_SESSION_LOCK)
      locked = true;
    if (w == WTS_SESSION_UNLOCK) {
      locked = false;
      last = now();
      dirty = true;
    }
    return 0;
  case WM_POWERBROADCAST:
    if (w == PBT_APMSUSPEND)
      sleeping = true;
    if (w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND) {
      sleeping = false;
      dirty = true;
      last = now();
    }
    if (w == PBT_POWERSETTINGCHANGE && l) {
      auto *s = (POWERBROADCAST_SETTING *)l;
      if (s->DataLength >= 4)
        dark = !s->Data[0];
    }
    return TRUE;
  case WM_CLOSE:
  case WM_ENDSESSION:
    quit = true;
    return 0;
  }
  return DefWindowProc(h, u, w, l);
}
void stepTest() {
  if (!stress)
    return;
  int part = int(now() - start);
  if (part <= stage)
    return;
  stage = part;
  int mod = stage % 10;
  phaseNo = mod + 10;
  if (stage == 1) {
    bool ok = importFolder(home / "examples" / "aurora");
    logText(ok ? L"IMPORT OK" : L"IMPORT FAILED");
    if (ok) {
      int i = selection;
      bool bad = importFolder(home / "examples" / "invalid");
      logText(!bad && scene ? L"REJECT OK" : L"REJECT FAILED");
      selection = i;
    }
  }
  if (mod == 2)
    openForm();
  if (mod == 3 && form)
    DestroyWindow(form);
  if (mod == 4 || mod == 5)
    toggle();
  if (mod == 6 && library.size() > 1)
    play(1);
  if (mod == 7)
    play(0);
  if (mod == 8) {
    cfg.quality = 0;
    save();
    readSettings();
  }
  if (mod == 9) {
    cfg.quality = 1;
    save();
  }
  diagnostic();
}
void run() {
  HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2, TIMER_ALL_ACCESS);
  if (!timer)
    timer = CreateWaitableTimer(nullptr, FALSE, nullptr);
  double checkTime = 0;
  last = lastStats = now();
  while (!quit) {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT)
        quit = true;
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    if (quit)
      break;
    auto tm = now();
    if (tm >= checkTime) {
      checkTime = tm + .8;
      full = cfg.automatic && DesktopHost::fullscreen(window);
      if (!registered)
        installTray();
      if (window && !preview &&
          (!IsWindow(window) || !IsWindow(shell.icons) ||
           GetParent(window) != shell.parent))
        rebuild = true;
      if (rebuild && tm >= lastRetry + 3) {
        lastRetry = tm;
        rebuild = false;
        if (cfg.applied && !preview) {
          releaseFrame();
          if (!play(current()))
            rebuild = true;
        }
      }
    }
    if (bench) {
      if (tm - start >= secLimit)
        break;
      stepTest();
    }
    if (window && scene && gpu && ((!stopped() && tm >= nextFrame) || dirty)) {
      try {
        frame(dirty || stopped());
        nextFrame += 1. / rate();
        if (nextFrame < now() - .012 || nextFrame > now() + .1)
          nextFrame = now();
      } catch (const exception &e) {
        releaseFrame();
        logText(wide(e.what()));
        rebuild = cfg.applied;
        lastRetry = now();
      }
    }
    if (stopped()) {
      last = now();
      nextFrame = last;
    }
    tm = now();
    if (tm - lastStats >= 1) {
      fps = frames / (tm - lastStats);
      frames = 0;
      lastStats = tm;
      diagnostic();
      update();
    }
    double wait = min(checkTime, lastStats + 1);
    if (window && scene && !stopped())
      wait = min(wait, nextFrame);
    double delay = clamp(wait - now(), .0004, .9);
    LARGE_INTEGER due;
    due.QuadPart = -LONGLONG(delay * 1e7);
    if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
      MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT,
                                  MWMO_INPUTAVAILABLE);
    else
      MsgWaitForMultipleObjectsEx(0, nullptr, DWORD(delay * 1000) + 1,
                                  QS_ALLINPUT, MWMO_INPUTAVAILABLE);
  }
  if (timer)
    CloseHandle(timer);
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
  inst = hi;
  start = now();
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  wchar_t path[32768];
  GetModuleFileNameW(nullptr, path, 32768);
  exe = path;
  home = exe.parent_path();
  int argc;
  auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  wstring arg = argc > 1 ? argv[1] : L"";
  P src = argc > 2 ? argv[2] : L"";
  bench = arg == L"--measure" || arg == L"--stress"||arg==L"--measure-d3d";
  cfg.hardware=arg==L"--measure-d3d";
  stress = arg == L"--stress";
  if (bench)
    secLimit = clamp(argc > 2 ? _wtoi(argv[2]) : (stress ? 65 : 910), 5, 86400);
  LocalFree(argv);
  showMsg = RegisterWindowMessage(L"FrostWall.Raise.1");
  taskbar = RegisterWindowMessage(L"TaskbarCreated");
  auto lock = CreateMutex(nullptr, FALSE, L"Local\\FrostWall.Instance.1");
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    if (!bench) {
      HWND h = FindWindow(L"FW.Control", L"FrostWall");
      if (h) {
        AllowSetForegroundWindow(ASFW_ANY);
        PostMessage(h, showMsg, 0, 0);
      }
    }
    return 2;
  }
  int result = 0;
  try {
    PWSTR local = nullptr;
    hr(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local),
       "LocalAppData");
    root = P(local) / "FrostWall";
    CoTaskMemFree(local);
    if (bench)
      root = root / "tests" / to_string(GetCurrentProcessId());
    for (auto folder : {"cache", "wallpapers", "logs"})
      fs::create_directories(root / folder);
    settings = root / "settings.json";
    logfile = root / "logs" / "FrostWall.log";
    if (bench) {
      stats.open(root / "samples.csv");
      stats << "seconds,phase,ws,private,peakWS,peakCommit,frames,fps,paused,"
               "form,window,preview,quality,scene"
            << endl;
      diagnostic();
    } else
      readSettings();
    libraryScan();
    auto reg = [](const wchar_t *name, WNDPROC proc) {
      WNDCLASSW c{};
      c.lpfnWndProc = proc;
      c.lpszClassName = name;
      c.hInstance = inst;
      c.hCursor = LoadCursor(nullptr, IDC_ARROW);
      c.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
      check(RegisterClassW(&c) != 0, "Класс окна");
    };
    reg(L"FW.Frame", surface);
    reg(L"FW.Control", control);
    reg(L"FW.Options", UI::proc);
    ctrl =
        CreateWindowExW(WS_EX_TOOLWINDOW, L"FW.Control", L"FrostWall", WS_POPUP,
                        0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    check(ctrl, "Окно управления");
    WTSRegisterSessionNotification(ctrl, NOTIFY_FOR_THIS_SESSION);
    GUID display = {0x6fe69556,
                    0x704a,
                    0x47a0,
                    {0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}};
    auto power = RegisterPowerSettingNotification(ctrl, &display,
                                                  DEVICE_NOTIFY_WINDOW_HANDLE);
    installTray();
    phaseNo = 1;
    diagnostic();
    logText(registered ? L"TRAY OK" : L"TRAY FAILED");
    if (bench || cfg.applied) {
      if (!play(current())) {
        if (bench) {
          result = 3;
          quit = true;
        } else
          openForm();
      }
    }
    if (arg == L"--import" && !src.empty())
      importFolder(src);
    if (!bench &&
        (!cfg.minimized || !cfg.applied || arg == L"--import" || !registered))
      openForm();
    diagnostic();
    phaseNo = 2;
    if (!quit)
      run();
    phaseNo = 3;
    diagnostic();
    if (form)
      DestroyWindow(form);
    releaseFrame();
    Shell_NotifyIcon(NIM_DELETE, &tray);
    if (power)
      UnregisterPowerSettingNotification(power);
    WTSUnRegisterSessionNotification(ctrl);
    DestroyWindow(ctrl);
    logText(L"EXIT");
  } catch (exception &e) {
    if (!bench)
      MessageBoxW(nullptr, wide(e.what()).c_str(), L"FrostWall", MB_ICONERROR);
    result = 1;
  }
  if (lock)
    CloseHandle(lock);
  CoUninitialize();
  return result;
}
