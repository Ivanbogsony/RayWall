#include "DesktopHost.h"
#include "render.h"
#include "beat.h"
#include "movie.h"
#include "audio.h"
unique_ptr<Movie> movie;
bool musical(const string& id){return id=="alienbeat"||movieFrames(id);}
bool& soundOf(const string& id){return movieFrames(id)?cfg.movieSound:cfg.beatSound;}
BeatPlayer beat;
#include <dbt.h>
#include <iomanip>
#include <shobjidl.h>
#include <sstream>
HINSTANCE inst;
HWND ctrl, form, window, mirror;
UINT taskbar, showMsg, applyMsg;
NOTIFYICONDATAW tray{};
unique_ptr<GPU> gpu;
unique_ptr<Scene> scene;
unique_ptr<GPU> secondGpu;
unique_ptr<Scene> secondScene;
unique_ptr<Movie> secondMovie;
double secondTime=0;
void clearSecond(){
  secondMovie.reset();secondScene.reset();secondGpu.reset();secondTime=0;
}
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
bool gameOpen=false,cold=false;
bool stopped() {
  return gameOpen || paused || locked || dark || sleeping ||
         (cfg.automatic && full && !preview) ||
         (preview && window && IsIconic(window));
}
int rate() { return gpu && gpu->cpu ? 15 : min(cfg.cap, array<int, 3>{24, 30, 60}[cfg.quality]); }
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
      c.tileSize=clamp(c.tileSize,55,125);
      for(int* v:{&c.drift,&c.spin,&c.neon,&c.flakes}) *v=clamp(*v,0,200);
      c.models &= 1023;
      for(auto &v:c.holiday)v=clamp(v,0,200);
      for(auto &v:c.orbit)v=clamp(v,0,200);
      if(!c.models)c.models=1023;
      cfg = c;
    }
  } catch (...) {
  }
}
void libraryScan() {
  library.clear();
  for (auto base : {home / L"scenes", root / L"wallpapers",home / L"Wallpapers"}) {
    error_code ec;
    for (auto &f : fs::directory_iterator(base, ec)) {
      if (library.size() >= 128)
        break;
      try {
        if (f.is_directory() && plain(f.path())) {
          auto m = manifest(f.path());
          m.custom=base!=home/L"scenes";
          if(base==home/L"Wallpapers"){
            if(movieFrames(m.id)||isSpecial(m.id)||m.id=="planet"||m.id=="vibe"||m.id=="tinsel")continue;
            Scene verify(m.dir,nullptr);
            if(!m.preview.empty()){int count=0;Image im(m.dir/"preview.png",640,count);}
          }else if (f.path().filename() != P(m.id))
            continue;
          if (none_of(library.begin(), library.end(),
                      [&](auto &x) { return x.id == m.id; }))
            library.push_back(m);
        }
      } catch (const exception& e) {
        if(base==home/L"Wallpapers")logText(f.path().filename().wstring()+L" — "+wide(e.what()));
      }
    }
  }
  check(!library.empty(), "Не найдена папка scenes с обоями рядом с EXE");
  selection = 0;
  for (int i = 0; i < int(library.size()); i++)
    if (library[i].id == cfg.id)
      selection = i;
}
void openForm();
#include "dock.h"
void releaseFrame() {
  cold=false;bars.close();hideDock();
  clearSecond();
  beat.close();
  movie.reset();
  scene.reset();
  gpu.reset();
  if(mirror&&IsWindow(mirror))DestroyWindow(mirror);
  mirror=nullptr;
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
void toggleSound(const string& id) {
  auto& sound=soundOf(id); sound=!sound;
  if (!sound && scene && scene->info.id==id) beat.close();
  beat.retry=0;
  save();
  update();
}
void hibernate(){
 if(!scene||cold||preview||bench)return;
 beat.close();movie.reset();secondMovie.reset();
 if(mediaStarted){MFShutdown();mediaStarted=false;}
 auto drop=[](Scene* s,GPU* g){
  if(!s||!g)return;
  for(auto& [key,tex]:s->textures){vector<UINT>().swap(tex.pixels);tex.view.Reset();}
  if(g->cpu){vector<UINT>().swap(g->cpu->screen);vector<Vertex>().swap(g->cpu->stream);}
 };
 drop(scene.get(),gpu.get());drop(secondScene.get(),secondGpu.get());cold=true;
}
void frame(bool initial = false) {
 if(cold){
  auto restore=[](auto& s,auto& g,auto& film,double at){
   if(!s||!g)return;auto info=s->info;
   if(g->cpu)g->cpu->screen.resize(size_t(g->W)*g->H);
   s=make_unique<Scene>(info.dir,g.get());
   if(int count=movieFrames(info.id)){film=make_unique<Movie>(*g,info.dir,rate()>30,count);film->resume(at);}
  };
  restore(scene,gpu,movie,anim);restore(secondScene,secondGpu,secondMovie,secondTime);
  cold=false;initial=true;
 }
  double tm = now();
  if(!initial&&secondScene){
    auto &id=secondScene->info.id;
    secondTime+=clamp(tm-last,0.,.12)*(id=="planet"?cfg.orbit[5]*.01:(id=="vibe"||id=="tinsel"||musical(id))?1.:cfg.motion*.01);
  }
  if (!initial)
    anim += clamp(tm - last, 0., .12) * (scene->info.id=="planet"?cfg.orbit[5]*.01:(scene->info.id=="vibe" || scene->info.id=="tinsel" || musical(scene->info.id))?1.:cfg.motion*.01);
  last = tm;
  if (musical(scene->info.id) && soundOf(scene->info.id) && !bench && !stopped() && tm>=beat.retry) {
    if (!beat.sync(window,scene->info.dir,anim,movie?movie->count:412)) {
      beat.close();
      beat.retry=tm+5;
      status=L"Звук недоступен. Проверьте устройство вывода и файл beat.pcm";
      logText(status);
    }
  }
  if((scene->info.id=="cava"||(secondScene&&secondScene->info.id=="cava"))&&!preview&&!bench&&!stopped())bars.tick();else bars.close();
  Painter p{*gpu, *scene, anim};
  if(movie)movie->draw(p);else p.frame();
  if(secondScene){
    Painter other{*secondGpu,*secondScene,secondTime};
    if(secondMovie)secondMovie->draw(other);else other.frame();
  }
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
bool play(int index, bool asPreview = false, bool recovering = false) {
  auto m = library.at(index);
  bool rendering = false;
  try {
    if (cold || !window || !IsWindow(window) || asPreview != preview || rebuild || (mirror&&!cfg.secondId.empty()) ||
        (gpu && gpu->cpu && (movie?movie->count:0)!=movieFrames(m.id)) ||
        (!asPreview && !DesktopHost::valid(shell, window))) {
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
              "Не удалось подключиться к рабочему столу. Дождитесь загрузки Проводника и нажмите «Применить».");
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
      rendering = true;
      gpu = make_unique<GPU>(window, w, h, movieFrames(m.id));
      diagnostic();
      logText(L"GPU " + gpu->adapter);
      if(!asPreview&&cfg.dual){
        RECT r=DesktopHost::secondary();
        if(!IsRectEmpty(&r)){
          mirror=DesktopHost::attach(shell,inst,r.right-r.left,r.bottom-r.top,r.left,r.top);
          if(mirror&&DesktopHost::show(shell,mirror)){
            try{
              auto item=find_if(library.begin(),library.end(),[&](const Manifest& entry){return entry.id==cfg.secondId;});
              if(item!=library.end()&&item->id!=m.id){
                try{
                  int frames2=movieFrames(item->id);
                  secondGpu=make_unique<GPU>(mirror,r.right-r.left,r.bottom-r.top,frames2);
                  secondScene=make_unique<Scene>(item->dir,secondGpu.get());
                  if(frames2)secondMovie=make_unique<Movie>(*secondGpu,item->dir,rate()>30,frames2);
                  logText(L"Second scene "+wide(item->id));
                }catch(...){clearSecond();logText(L"Second scene unavailable, using mirror");}
              }
              if(!secondScene)gpu->setMirror(mirror);
              logText(L"Mirror OK "+to_wstring(r.left)+L","+to_wstring(r.top)+L" "+to_wstring(r.right-r.left)+L"x"+to_wstring(r.bottom-r.top));
            }catch(...){DestroyWindow(mirror);mirror=nullptr;logText(L"Mirror DXGI failed");}
          }else{
            if(mirror)DestroyWindow(mirror);
            mirror=nullptr;logText(L"Mirror attach failed");
          }
        }
      }
    }
    rendering = false;
    auto tmp = make_unique<Scene>(m.dir, gpu.get());
    beat.close();
    unique_ptr<Movie> video;
    if(bool(movieFrames(m.id)))video=make_unique<Movie>(*gpu,m.dir,rate()>30,movieFrames(m.id));
    movie=move(video);
    hideDock();bars.close();cold=false;scene = move(tmp);
    diagnostic();
    anim = 0;secondTime=0;
    if (preview)
      ShowWindow(window, SW_SHOW);
    else {
      check(DesktopHost::show(shell, window),
            "Проводник изменил порядок окон рабочего стола. Нажмите «Применить» ещё раз.");
      logText(shell.raised ? L"Desktop OK: icons > layered alpha 255 > WorkerW"
                           : L"Desktop OK: classic WorkerW");
    }
    rendering = true;
    full=!bench && !preview && cfg.automatic && DesktopHost::appActive(window,mirror);
    frame(true);
    rendering = false;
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
    if (!scene || rendering)
      releaseFrame();
    if (rendering && cfg.hardware && !bench) {
      logText(L"Direct3D -> CPU: " + wide(e.what()));
      cfg.hardware = false;
      return play(index, asPreview, recovering);
    }
    rebuild = cfg.applied && !window && !asPreview;
    lastRetry = now();
    if (recovering) {
      logText(wide(e.what()));
      status = L"Восстанавливаем обои…  " + wide(e.what());
      update();
    } else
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
    if(bool(movieFrames(m.id))){
      for(auto name:{"eco.mp4","full.mp4"}){
        auto path=folder/"assets"/name;
        check(plain(folder/"assets")&&plain(path)&&fs::is_regular_file(path)&&fs::file_size(path)<134217728,"Видео недоступно");
        fs::copy_file(path,stageDir/"assets"/name);
      }
    }
    if (musical(m.id) && BeatPlayer::available(folder,(movieFrames(m.id)?movieFrames(m.id):412)*3200))
      fs::copy_file(folder/"assets"/"beat.pcm", stageDir/"assets"/"beat.pcm");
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
void disableWallpaper() {
  releaseFrame();
  rebuild = paused = cfg.applied = false;
  save();
  status = L"Обои отключены";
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
  if (scene && musical(scene->info.id))
    AppendMenu(h,soundOf(scene->info.id)?MF_CHECKED:0,5,L"Звук обоев");
  AppendMenu(h,cfg.dual?MF_CHECKED:0,6,L"На двух мониторах");
  HMENU other=CreatePopupMenu();
  AppendMenu(other,cfg.secondId.empty()?MF_CHECKED:0,7,L"Как на основном");
  AppendMenu(other,MF_SEPARATOR,0,nullptr);
  for(int i=0;i<int(library.size());++i)
    AppendMenu(other,cfg.secondId==library[i].id?MF_CHECKED:0,10000+i,wide(library[i].title).c_str());
  AppendMenu(h,MF_POPUP,(UINT_PTR)other,L"Второй монитор");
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
  if(r==7||(r>=10000&&r<10000+int(library.size()))){
    cfg.secondId=r==7?string():library.at(r-10000).id;
    cfg.dual=true;save();if(!preview&&cfg.applied)rebuild=true;
    return;
  }
  if (r == 6){cfg.dual=!cfg.dual;save();if(!preview&&cfg.applied)rebuild=true;}
  if (r == 5 && scene) toggleSound(scene->info.id);
  if (r == 4)
    disableWallpaper();
  if (r >= 100) {
    selection = r - 100;
    paused = false;
    play(selection);
    refreshList();
  }
}
#include "ui.h"
#include "watch.h"
LRESULT CALLBACK surface(HWND h, UINT u, WPARAM w, LPARAM l) {
  if (u == WM_PAINT) {
    PAINTSTRUCT ps{};
    BeginPaint(h, &ps);
    EndPaint(h, &ps);
    if (h == window || h == mirror)
      dirty = true;
    return 0;
  }
  if (u == WM_NCHITTEST && !(GetWindowLongPtr(h, GWL_STYLE) & WS_CAPTION))
    return HTTRANSPARENT;
  if (u == WM_MOUSEACTIVATE && !preview)
    return MA_NOACTIVATE;
  if (u == WM_ERASEBKGND)
    return 1;
  if (u == WM_CLOSE) {
    if (h == window && preview)
      PostMessage(ctrl, WM_APP + 4, 0, (LPARAM)h);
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
  if (u == applyMsg && applyMsg && !bench) {
    paused = false;
    play(selection);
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
    if (!preview || (HWND)l != window)
      return 0;
    releaseFrame();
    if (cfg.applied)
      play(current());
    else {
      status = L"Обои отключены";
      update();
    }
    return 0;
  case WM_DISPLAYCHANGE:
    update();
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
  PackWatcher packs;if(!bench)packs.start();
  HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2, TIMER_ALL_ACCESS);
  if (!timer)
    timer = CreateWaitableTimer(nullptr, FALSE, nullptr);
  double checkTime = 0, idleStart=0, focusTime=0;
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
    if (tm >= focusTime) {
      focusTime = tm + (window && cfg.automatic && !preview ? .12 : .45);
      bool wasCovered=full;
      full = !bench && !preview && cfg.automatic && window && DesktopHost::appActive(window,mirror);
      if(wasCovered!=full) update();
      if(wasCovered && !full){last=tm;nextFrame=tm;dirty=true;}
    }
    if(tm>=checkTime){
      checkTime=tm+.45;if(!bench)packs.poll(tm);syncDock();
      if (!registered)
        installTray();
      if (window && !preview && (!DesktopHost::valid(shell, window)||(mirror&&!DesktopHost::valid(shell,mirror))))
        rebuild = true;
      if (rebuild && tm >= lastRetry + 3) {
        lastRetry = tm;
        rebuild = false;
        if (cfg.applied && !preview) {
          releaseFrame();
          if (!play(current(), false, true))
            rebuild = true;
        }
      }
    }
    if (bench) {
      if (tm - start >= secLimit)
        break;
      stepTest();
    }
    if (window && scene && gpu && !locked && !dark && !sleeping &&
        !gameOpen && !(cfg.automatic && full && !preview) &&
        ((!stopped() && tm >= nextFrame) || dirty)) {
      try {
        frame(dirty || stopped());
        nextFrame = tm + 1. / rate();
        if(nextFrame < now()) nextFrame=now()+.004;
      } catch (const exception &e) {
        if (cfg.hardware && !bench && !preview && DesktopHost::valid(shell, window))
          cfg.hardware = false;
        releaseFrame();
        logText(wide(e.what()));
        rebuild = cfg.applied;
        status = rebuild ? L"Восстанавливаем обои…" : wide(e.what());
        update();
        lastRetry = now();
      }
    }
    if (!stopped()) idleStart=0;
    if (stopped()) {
      beat.stop();bars.close();

      if(!idleStart) idleStart=tm;
      if(tm-idleStart>6)hibernate();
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
    double wait = min({focusTime,checkTime, lastStats + 1});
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
  if(bench) cfg.hardware=arg==L"--measure-d3d";
  stress = arg == L"--stress";
  if (bench)
    secLimit = clamp(argc > 2 ? _wtoi(argv[2]) : (stress ? 65 : 910), 5, 86400);
  bool monitorTest=bench&&argc>4&&wstring(argv[4])==L"monitor-test";
  bool snowTest=bench&&argc>3&&wstring(argv[3])==L"tinsel";
  if(snowTest&&argc>4&&wstring(argv[4])==L"4k")cfg.ultra=true;
  if(snowTest&&argc>4&&wstring(argv[4])==L"dual-test")cfg.secondId="ascension";
  bool movieTest=bench&&argc>3&&wstring(argv[3])==L"ascension";
  if(movieTest&&argc>4&&wstring(argv[4])==L"60"){cfg.quality=2;cfg.cap=60;}
  LocalFree(argv);
  showMsg = RegisterWindowMessage(L"FrostWall.Raise.1");
  applyMsg = RegisterWindowMessage(L"FrostWall.Apply.1");
  taskbar = RegisterWindowMessage(L"TaskbarCreated");
  const bool apply = arg == L"--apply";
  HANDLE lock = nullptr;
  for (int attempt = 0; attempt < 60; ++attempt) {
    lock = CreateMutex(nullptr, FALSE, L"Local\\FrostWall.Instance.1");
    if (!lock)
      return 2;
    if (GetLastError() != ERROR_ALREADY_EXISTS)
      break;
    CloseHandle(lock);
    lock = nullptr;
    if (bench)
      return 2;
    // A real launch takes precedence over a temporary measurement.
    if (HWND test = FindWindow(L"FW.Control", L"FrostWall.Measure")) {
      PostMessage(test, WM_CLOSE, 0, 0);
    } else {
      HWND h = FindWindow(L"FW.Control", L"FrostWall");
      if (h) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        AllowSetForegroundWindow(pid);
        PostMessage(h, apply ? applyMsg : showMsg, 0, 0);
        return 0;
      }
    }
    Sleep(50);
  }
  if (!lock)
    return 2;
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
    appPaths(false);settings = root / "settings.json";
    logfile = root / "logs" / "FrostWall.log";
    if (bench) {
      stats.open(root / "samples.csv");
      stats << "seconds,phase,ws,private,peakWS,peakCommit,frames,fps,paused,"
               "form,window,preview,quality,scene"
            << endl;
      diagnostic();
    } else
      readSettings();
    if(arg==L"--apply" && src==L"vibe")cfg.id="vibe";
    if(arg==L"--apply" && src==L"planet")cfg.id="planet";
    if(apply && src==L"chess")cfg.id="chess";
    if(apply && src==L"prism")cfg.id="prism";
    if((apply && src==L"tinsel")||snowTest) cfg.id="tinsel";
    if((apply && src==L"ascension")||movieTest)cfg.id="ascension";
    if(apply&&!src.empty()){auto argId=src.u8string();string name(argId.begin(),argId.end());if(safe(name))cfg.id=name;}
    libraryScan();
    auto reg = [](const wchar_t *name, WNDPROC proc) {
      WNDCLASSW c{};
      c.lpfnWndProc = proc;
      c.lpszClassName = name;
      if(proc==dockProc)c.style|=CS_DBLCLKS;
      c.hInstance = inst;
      c.hCursor = LoadCursor(nullptr, IDC_ARROW);
      c.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
      check(RegisterClassW(&c) != 0, "Класс окна");
    };
    reg(L"FW.Dock",dockProc);reg(L"FW.Frame", surface);
    reg(L"FW.Control", control);
    reg(L"FW.Options", UI::proc);
    ctrl =
        CreateWindowExW(WS_EX_TOOLWINDOW, L"FW.Control",
                        bench ? L"FrostWall.Measure" : L"FrostWall", WS_POPUP,
                        0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    check(ctrl, "Окно управления");
    WTSRegisterSessionNotification(ctrl, NOTIFY_FOR_THIS_SESSION);
    GUID display = {0x6fe69556,
                    0x704a,
                    0x47a0,
                    {0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}};
    auto power = RegisterPowerSettingNotification(ctrl, &display,
                                                  DEVICE_NOTIFY_WINDOW_HANDLE);
    if (bench)
      registered = true;
    else
      installTray();
    phaseNo = 1;
    diagnostic();
    logText(bench ? L"TEST" : (registered ? L"TRAY OK" : L"TRAY FAILED"));
    if (bench || apply || cfg.applied) {
      if (!play(current())) {
        if (bench) {
          result = 3;
          quit = true;
        } else
          openForm();
      }
    }
    if(monitorTest&&!quit){
      form=CreateWindowExW(0,L"FW.Options",L"FrostWall.Test",WS_POPUP,0,0,UI::width,UI::height,nullptr,nullptr,inst,nullptr);
      check(form,"Test window");
      UI::refresh();
      HDC real=GetDC(form),dc=CreateCompatibleDC(real);
      auto image=CreateCompatibleBitmap(real,UI::width,UI::height);
      auto prev=SelectObject(dc,image);
      auto assign=[&](int x,string id,string a,string b){
        for(int i=0;i<int(library.size());i++)if(library[i].id==id)selection=i;
        UI::refresh();UI::paint(dc);UI::clicked(x,358);UI::paint(dc);UI::clicked(130,410);UI::paint(dc);
        check(scene&&scene->info.id==a&&mirror&&cfg.dual&&cfg.id==a&&cfg.secondId==b,"monitor assignment");
        check(b.empty()?gpu->mirror==mirror:secondScene&&secondScene->info.id==b,"monitor scene");
        logText(L"Assignment OK "+wide(a)+L" / "+(b.empty()?L"mirror":wide(b)));
      };
      assign(80,"winter","winter","tinsel");
      assign(170,"planet","winter","planet");
      assign(275,"tinsel","tinsel","");
      SelectObject(dc,prev);DeleteObject(image);DeleteDC(dc);ReleaseDC(form,real);
      DestroyWindow(form);form=nullptr;
    }
    if (arg == L"--import" && !src.empty())
      importFolder(src);
    if (!bench &&
        ((!apply && !cfg.minimized) || !cfg.applied || arg == L"--import" || !registered))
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
  if(mediaStarted)MFShutdown();
  CoUninitialize();
  return result;
}

