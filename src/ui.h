#pragma once
const wchar_t *runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool autorun() {
  wchar_t val[2048];
  DWORD n = sizeof val;
  return RegGetValue(HKEY_CURRENT_USER, runKey, L"FrostWall", RRF_RT_REG_SZ,
                     nullptr, val, &n) == ERROR_SUCCESS &&
         wstring(val) == L"\"" + exe.wstring() + L"\" --startup";
}
void setRun() {
  if (bench)
    return;
  auto v = L"\"" + exe.wstring() + L"\" --startup";
  bool on = autorun();
  auto r = on ? RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"FrostWall")
              : RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"FrostWall", REG_SZ,
                                v.c_str(), DWORD((v.size() + 1) * 2));
  if (r != ERROR_SUCCESS)
    error(L"Windows отклонила изменение автозапуска");
}
namespace UI {
constexpr int width = 1120, height = 756;
float scale = 1;
int px(int n) { return int(n * scale + .5f); }
int options = 0, drag = -1;
vector<BYTE> thumb;
BITMAPINFO bmp{};
HFONT fonts[4];
wstring description;
int offsetX=0,offsetY=0;
int *sliders[] = {&cfg.snow,    &cfg.wind, &cfg.light,
                  &cfg.flicker, &cfg.warm, &cfg.motion};
wstring names[] = {L"Снег",     L"Ветер",       L"Огни гирлянд",
                   L"Мерцание", L"Тёплый свет", L"Движение"};
int keys[] = {0, 1, 2, 3, 4, 7};
int *partySliders[] = {&cfg.tileSize, &cfg.drift, &cfg.spin, &cfg.neon,
                       &cfg.flakes};
const wchar_t *partyNames[] = {L"Размер", L"Парение", L"Вращение", L"Неон",
                               L"Снег"};
const wchar_t *logos[] = {L"ChatGPT", L"Claude",      L"Gemini",
                          L"Grok",    L"DeepSeek",    L"Qwen",
                          L"Cursor",  L"Antigravity", L"Kimi", L"Бог Сони AI"};
bool partySelected() { return library[selection].id == "vibe"; }
bool planetSelected(){return library[selection].id=="planet";}
const wchar_t *planetNames[]={L"Плашки",L"Парение",L"Звёзды",L"Орбита",L"Водопады",L"Скорость"};
int logoCount() {
  int n = 0;
  for (int i = 0; i < 10; i++)
    if (cfg.models & (1 << i))
      ++n;
  return n;
}
struct Button {
  RECT rect;
  int id;
};
vector<Button> hits;
void refresh() {
  vector<BYTE>().swap(thumb);
  options = 0;
  auto &m = library.at(selection);
  description.clear();
  try{description=wide(str(readJ(m.dir/"manifest.json",32768),"description"));}catch(...){}
  try {
    auto j = readJ(m.dir / "scene.json");
    if(j.contains("parameters"))for (auto &v : j.at("parameters"))
      options |= 1 << indexOf(controls, v.get<string>());
    if (m.preview.empty())
      return;
    int count = 0;
    Image im(m.dir / "preview.png", 640, count);
    auto &b = bmp.bmiHeader;
    b.biSize = sizeof b;
    b.biPlanes = 1;
    b.biBitCount = 32;
    b.biWidth = im.w;
    b.biHeight = -int(im.h);
    thumb.resize(count);
    hr(im.convert->CopyPixels(nullptr, 4 * im.w, count, thumb.data()),
       "Миниатюра");
  } catch (...) {
    thumb.clear();
  }
}
int tab=0, page=0, hover=0;
double started=0;
HBITMAP prior=nullptr;
const wchar_t *categories[]={L"Все",L"Нейросети",L"Новый год",L"Космос",L"Эдиты"};
bool matches(const string& id,int n){
  switch(n){
    case 1:return id=="vibe"||id=="planet";
    case 2:return id=="vibe"||id=="winter";
    case 3:return id=="alien"||id=="alienbeat"||id=="planet";
    case 4:return movieFrames(id)!=0;
    default:return true;
  }
}
vector<int> filtered(){
  vector<int> out;
  for(int i=0;i<int(library.size());++i) if(matches(library[i].id,tab))out.push_back(i);
  return out;
}
void finish(){
  if(prior) DeleteObject(prior);
  prior=nullptr;
  if(form)KillTimer(form,71);
}
void transition(){
  finish();
  BOOL animate=TRUE;
  SystemParametersInfo(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
  if(!form||!animate||IsIconic(form))return;
  HDC src=GetDC(form), tmp=CreateCompatibleDC(src);
  prior=CreateCompatibleBitmap(src,px(width),px(height));
  if(prior){
    auto old=SelectObject(tmp,prior);
    BitBlt(tmp,0,0,px(width),px(height),src,0,0,SRCCOPY);
    SelectObject(tmp,old);
  }
  DeleteDC(tmp);ReleaseDC(form,src);
  started=now();
  if(prior&&!SetTimer(form,71,15,nullptr))finish();
}
struct Card{
  BITMAPINFO info{};
  vector<BYTE> data;
  void load(const Manifest& item){
    if(item.preview.empty())return;
    try{
      int count=0;
      Image im(item.dir/"preview.png",640,count);
      ComPtr<IWICImagingFactory> factory;
      ComPtr<IWICBitmapScaler> scaler;
      hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)),"WIC");
      hr(factory->CreateBitmapScaler(&scaler),"WIC");
      hr(scaler->Initialize(im.convert.Get(),256,144,WICBitmapInterpolationModeFant),"Scale");
      auto& b=info.bmiHeader;
      b.biSize=sizeof b;b.biPlanes=1;b.biBitCount=32;b.biWidth=256;b.biHeight=-144;
      data.resize(256*144*4);
      hr(scaler->CopyPixels(nullptr,1024,UINT(data.size()),data.data()),"Card");
    }catch(...){data.clear();}
  }
};
map<int,Card> cards;
void selectItem(int i){
  if(i<0||i>=int(library.size()))return;
  transition();selection=i;refresh();started=now();hover=0;update();
}
void step(int amount){
  auto list=filtered();
  int n=int(list.size());
  if(!n)return;
  int i=int(find(list.begin(),list.end(),selection)-list.begin());
  selectItem(list[(i+amount+n)%n]);
}
constexpr COLORREF bg = RGB(11, 14, 19), panel = RGB(22, 27, 36),
                   button = RGB(34, 43, 56), text = RGB(231, 241, 255),
                   muted = RGB(166, 187, 214), blue = RGB(101, 227, 246);
RECT rect(int x, int y, int w, int h) {
  x+=offsetX; y+=offsetY;
  return {px(x), px(y), px(x + w), px(y + h)};
}
void fill(HDC dc, RECT r, COLORREF col, int round = 0) {
  SetDCBrushColor(dc, col);
  if (round) {
    RoundRect(dc, r.left, r.top, r.right, r.bottom, px(round), px(round));
  } else
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
void paint(HDC real) {
  HDC dc = CreateCompatibleDC(real);
  HBITMAP buffer = CreateCompatibleBitmap(real, px(width), px(height));
  auto orig = SelectObject(dc, buffer);
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetBkMode(dc, TRANSPARENT);
  hits.clear();
  fill(dc, rect(0, 0, width, height), bg);
  auto label = [&](wstring s, int x, int y, int w, int h, COLORREF c = text,
                   int font = 0, int align = DT_LEFT) {
    auto r = rect(x, y, w, h);
    SelectObject(dc, fonts[font]);
    SetTextColor(dc, c);
    DrawText(dc, s.c_str(), -1, &r,
             DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX |
                 align);
  };
  auto btn = [&](int id, int x, int y, int w, int h, wstring s,
                 bool active = false) {
    auto r = rect(x, y, w, h);
    fill(dc, r, active ? blue : hover==id?RGB(48,66,82):button, 12);
    label(s, x + 4, y, w - 8, h, active ? bg : text, 0, DT_CENTER);
    hits.push_back({r, id});
  };
  auto &item=library[selection];
  auto list=filtered();
  int pos=int(find(list.begin(),list.end(),selection)-list.begin());
  int first=clamp(pos-2,0,max(0,int(list.size())-5));
  auto number=[](int n){return (n<10?L"0":L"")+to_wstring(n);};
  fill(dc,rect(24,18,40,40),RGB(19,54,64),18);
  label(L"❄",24,17,40,40,blue,2,DT_CENTER);
  label(L"FrostWall",76,14,145,46,text,2);
  label(L"2.0   BETA",221,20,105,35,blue,1);
  label(!window?L"Обои выключены":stopped()?(full&&!paused?L"Автопауза":L"На паузе"):preview?L"Предпросмотр":to_wstring(int(fps+.5))+L" FPS",386,20,263,36,muted,0,DT_RIGHT);
  btn(4,674,19,166,38,L"＋  Добавить фон");
  btn(51,850,19,145,38,L"Настройки",page==2);
  btn(7,1005,19,91,38,L"В трей");
  auto picture=[&](RECT r,BITMAPINFO &info,vector<BYTE>& data){
    if(data.empty()){fill(dc,r,panel,12);return;}
    SetStretchBltMode(dc,HALFTONE);
    SetBrushOrgEx(dc,0,0,nullptr);
    StretchDIBits(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,0,0,
      info.bmiHeader.biWidth,-info.bmiHeader.biHeight,data.data(),&info,DIB_RGB_COLORS,SRCCOPY);
  };
  picture(rect(24,78,672,378),bmp,thumb);
  if(thumb.empty())label(L"Нет миниатюры",24,240,672,40,muted,0,DT_CENTER);
  fill(dc,rect(39,93,119,27),bg,24);
  label(L"●   ПРЕВЬЮ",39,93,119,27,blue,1,DT_CENTER);
  btn(3,541,401,138,39,L"▶   Просмотр");
  if(window)btn(6,40,401,139,39,paused?L"Продолжить":L"Ⅱ   Пауза",paused);
  fill(dc,rect(712,78,384,378),panel,24);
  if(page==0){
    label(movieFrames(item.id)?L"ВИДЕООБОИ":L"ЖИВАЯ СЦЕНА",735,100,330,24,blue,1);
    auto title=rect(734,130,340,74);
    SelectObject(dc,fonts[2]);SetTextColor(dc,text);
    DrawText(dc,wide(item.title).c_str(),-1,&title,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
    auto desc=rect(735,210,336,62);
    SelectObject(dc,fonts[0]);SetTextColor(dc,muted);
    DrawText(dc,description.c_str(),-1,&desc,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
    fill(dc,rect(735,279,338,1),button);
    label(cfg.hardware?(cfg.ultra?L"Direct3D 11   ·   4K UHD":L"Direct3D 11   ·   По экрану"):L"CPU   ·   15 FPS",735,286,338,28,muted,1);
    btn(50,735,324,235,42,L"Настройки обоев");
    btn(5,980,324,93,42,L"Папка");
    btn(2,735,378,338,54,L"Применить обои",true);
  }else if(page==2){
    label(L"Настройки",732,91,236,42,text,2);
    btn(52,977,96,98,33,L"Готово",true);
    btn(16,732,151,343,39,cfg.hardware?L"Графика  ·  Direct3D 11":L"Графика  ·  CPU");
    btn(53,732,200,343,39,!cfg.hardware?L"Разрешение  ·  CPU":cfg.ultra?L"Разрешение  ·  4K UHD":L"Разрешение  ·  По экрану",cfg.hardware&&cfg.ultra);
    btn(12,732,249,343,39,L"Автопауза в приложениях",cfg.automatic);
    btn(13,732,298,167,39,L"Автозапуск",autorun());
    btn(14,909,298,166,39,L"Старт в трее",cfg.minimized);
    btn(15,732,347,343,39,L"Диагностика");
    btn(17,732,396,343,39,L"Отключить обои");
  }else{
    label(L"Настройки обоев",731,88,235,38,text,3);
    btn(52,977,90,98,32,L"Готово",true);
    offsetX=370;offsetY=34;
    if(!musical(item.id)&&!partySelected()&&!options)
      label(L"Для сцены доступны качество и FPS",357,145,351,42,muted);
  if (musical(library[selection].id)) {
    label(L"Музыка обоев",357,104,342,30,text,1);
    btn(42,357,146,351,42,soundOf(library[selection].id)?L"Звук включён":L"Звук выключен",soundOf(library[selection].id));
    label(L"Музыка играет в такт движению.",357,203,351,26,muted);
    label(L"При паузе звук останавливается.",357,229,351,26,muted);
    if(library[selection].id=="chess" || library[selection].id=="prism")label(L"HD  ·  1280 × 720",357,300,351,28,blue,1);
    else if(library[selection].id=="ascension")label(L"Full HD  ·  1920 × 1080",357,300,351,28,blue,1);
  } else if (partySelected()) {
    for (int i = 0; i < 5; i++) {
      int y = 95 + 35 * i, v = *partySliders[i],
          pct = i == 0 ? (v - 55) * 160 / 70 : v * 4 / 5;
      label(partyNames[i], 357, y, 120, 26);
      label(to_wstring(v) + L"%", 659, y, 53, 26, muted, 1, DT_RIGHT);
      fill(dc, rect(490, y + 11, 160, 4), button);
      fill(dc, rect(490, y + 11, pct, 4), blue);
      fill(dc, rect(484 + pct, y + 6, 13, 14), blue, 14);
      hits.push_back({rect(482, y, 176, 27), 20 + i});
    }
    btn(30, 357, 272, 205, 30,
        L"Плашки   " + to_wstring(logoCount()) + L" / 10    ▾");
    btn(31, 568, 272, 140, 30, L"Столкновения", cfg.collide);
    btn(32, 357, 308, 105, 29, L"Курсор", cfg.interact);
    btn(33, 468, 308, 125, 29, L"Украшения", cfg.festive);
    btn(34, 599, 308, 109, 29, L"Салюты", cfg.fireworks);
    btn(35, 357, 343, 205, 30, L"До Нового года", cfg.countdown);
    btn(36, 568, 343, 140, 30, L"Сюжет", cfg.story);
  } else {
    for (int i = 0; i < 6; i++)
      if (options & (1 << keys[i])) {
        int y = 101 + i * 38;
        label(planetSelected()?wstring(planetNames[i]):names[i], 357, y, 120, 26);
        int v = planetSelected()?cfg.orbit[i]:*sliders[i];
        label(to_wstring(v) + L"%", 659, y, 53, 26, muted, 1, DT_RIGHT);
        fill(dc, rect(490, y + 11, 160, 4), button);
        fill(dc, rect(490, y + 11, v * 4 / 5, 4), blue);
        fill(dc, rect(484 + v * 4 / 5, y + 6, 13, 14), blue, 14);
        hits.push_back({rect(482, y, 176, 27), 20 + i});
      }
    if(planetSelected()){
      btn(40,357,333,209,35,L"Космический корабль",cfg.pilot);
      btn(41,574,333,134,35,L"Курсор",cfg.tracking);
    }
    if (options & 32)
      btn(8, 357, 333, 209, 35,
          wstring(L"Попугай · ") + activityText[cfg.activity]);
    if (options & 64)
      btn(9, 574, 333, 134, 35, cfg.dance ? L"Танец  ✓" : L"Танец выкл.",
          cfg.dance);
  }
  btn(10, 357, 381, 209, 35, qualityText[cfg.quality]);
  btn(11, 574, 381, 134, 35, cfg.hardware ? L"Предел " + to_wstring(cfg.cap) + L" FPS" : L"CPU · 15 FPS");
    offsetX=offsetY=0;
  }
  label(L"Коллекция",24,471,159,47,text,2);
  label(to_wstring(list.size()),187,475,42,40,blue,0);
  int x=238;
  int widths[]={64,116,112,92,86};
  for(int n=0;n<5;n++){
    btn(60+n,x,479,widths[n],34,categories[n],tab==n);
    x+=widths[n]+8;
  }
  label(number(pos+1)+L" / "+number(int(list.size())),860,477,130,38,muted,0,DT_RIGHT);
  btn(70,1006,477,40,38,L"❮");btn(71,1056,477,40,38,L"❯");
  for(auto it=cards.begin();it!=cards.end();){
    if(find(list.begin()+first,list.begin()+min(first+5,int(list.size())),it->first)==list.begin()+min(first+5,int(list.size())))it=cards.erase(it);
    else ++it;
  }
  for(int i=first;i<min(first+5,int(list.size()));++i){
    int index=list[i],left=24+216*(i-first);
    bool active=index==selection;
    auto& m=library[index];
    auto [it,added]=cards.try_emplace(index);
    auto& card=it->second;
    if(added)card.load(m);
    fill(dc,rect(left,532,208,119),active?blue:hover==100+index?muted:button,10);
    picture(rect(left+2,534,204,115),card.info,card.data);
    label(wide(m.title),left+1,656,206,32,active?blue:text,0);
    hits.push_back({rect(left,532,208,156),100+index});
  }
  fill(dc,rect(24,699,1072,1),button);
  label(status,24,705,734,42,muted,0);
  label(L"←   →    Листать     ·     Esc    Назад",765,705,331,42,muted,1,DT_RIGHT);
  if(prior){
    double t=clamp((now()-started)/.245,0.,1.);
    if(t>=1)finish();
    else{
      HDC old=CreateCompatibleDC(real);
      auto saved=SelectObject(old,prior);
      BYTE alpha=BYTE(255*(1-t*t*(3-2*t)));
      AlphaBlend(dc,0,0,px(width),px(height),old,0,0,px(width),px(height),{AC_SRC_OVER,0,alpha,0});
      SelectObject(old,saved);DeleteDC(old);
    }
  }
  BitBlt(real, 0, 0, px(width), px(height), dc, 0, 0, SRCCOPY);
  SelectObject(dc, orig);
  DeleteObject(buffer);
  DeleteDC(dc);
}
void adjust(int x) {
  if (drag < 0)
    return;
  if(planetSelected()){
    cfg.orbit[drag]=clamp(int((x / scale - 860) * 1.25f),0,200);
  }else if (partySelected() && drag < 5) {
    float u = clamp((x / scale - 860) / 160.f, 0.f, 1.f);
    *partySliders[drag] = int(.5f + (drag == 0 ? 55 + 70 * u : 200 * u));
  } else
    *sliders[drag] = clamp(int((x / scale - 860) * 1.25f), 0, 200);
  dirty = true;
  update();
}
void clicked(int x, int y) {
  int id = 0;
  for (auto &r : hits)
    if (PtInRect(&r.rect, {x, y}))
      id = r.id;
  if(!id||drag>=0)return;
  if(id>=100){selectItem(id-100);return;}
  if(id==70||id==71){step(id==70?-1:1);return;}
  if(id>=60&&id<=64){
    tab=id-60;
    auto list=filtered();
    if(list.empty()){tab=0;update();return;}
    selectItem(matches(library[selection].id,tab)?selection:list.front());
    return;
  }
  if(id>=50&&id<=52){
    transition();page=id==52||page==id-49?0:id-49;hover=0;update();return;
  }
  if (id >= 20 && id < 26) {
    drag = id - 20;
    SetCapture(form);
    adjust(x);
    return;
  }
  switch (id) {
  case 42: toggleSound(library[selection].id); return;
  case 40: cfg.pilot=!cfg.pilot; break;
  case 41: cfg.tracking=!cfg.tracking; break;
  case 30: {
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < 10; i++)
      AppendMenu(menu, (cfg.models & (1 << i)) ? MF_CHECKED : 0, 1 + i,
                 logos[i]);
    AppendMenu(menu, MF_SEPARATOR, 0, 0);
    AppendMenu(menu, 0, 11, L"Показать все");
    POINT p{x, y};
    ClientToScreen(form, &p);
    int item = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, form, nullptr);
    DestroyMenu(menu);
    if (item == 11)
      cfg.models = 1023;
    else if (item > 0 && item <= 10) {
      int mask = cfg.models ^ (1 << (item - 1));
      if (mask)
        cfg.models = mask;
    }
    break;
  }
  case 31:
    cfg.collide = !cfg.collide;
    break;
  case 32:
    cfg.interact = !cfg.interact;
    break;
  case 33:
    cfg.festive = !cfg.festive;
    break;
  case 34:
    cfg.fireworks = !cfg.fireworks;
    break;
  case 35:
    cfg.countdown = !cfg.countdown;
    break;
  case 36:
    cfg.story = !cfg.story;
    break;
  case 2:
    paused = false;
    play(selection);
    break;
  case 3:
    play(selection, true);
    break;
  case 4:
    chooseFolder();
    break;
  case 5:
    ShellExecuteW(form, L"open", library[selection].dir.c_str(), 0, 0, SW_SHOW);
    break;
  case 6:
    if (window)
      toggle();
    break;
  case 7:
    if (registered)
      DestroyWindow(form);
    else
      error(L"Значок в трее недоступен. Оставьте окно открытым.");
    break;
  case 17:
    disableWallpaper();
    break;
  case 8:
    cfg.activity = (cfg.activity + 1) % 3;
    break;
  case 9:
    cfg.dance = !cfg.dance;
    break;
  case 10:
    cfg.quality = (cfg.quality + 1) % 3;
    if(movie && movie->rate!=(rate()>30?60:30)) { for(int i=0;i<int(library.size());++i) if(scene && library[i].id==scene->info.id){play(i,preview);break;} }
    break;
  case 11:
    if(!cfg.hardware) break;
    cfg.cap = cfg.cap == 60 ? 24 : cfg.cap == 24 ? 30 : 60;
    if(movie && movie->rate!=(rate()>30?60:30)) { for(int i=0;i<int(library.size());++i) if(scene && library[i].id==scene->info.id){play(i,preview);break;} }
    break;
  case 12:
    cfg.automatic = !cfg.automatic;
    break;
  case 13:
    setRun();
    break;
  case 14:
    cfg.minimized = !cfg.minimized;
    break;
  case 53:
  case 16: {
    if(id==53&&!cfg.hardware)return;
    auto &setting=id==53?cfg.ultra:cfg.hardware;
    setting=!setting;
    if (window) {
      bool p = preview;
      releaseFrame();
      if (!play(p ? selection : current(), p)) {
        setting=!setting;
        if (cfg.applied)
          play(current());
      }
    }
    break;
  }
  case 15: {
    PROCESS_MEMORY_COUNTERS_EX p = {};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&p,
                         sizeof p);
    wostringstream msg;
    msg << L"FrostWall 2.0 beta x64\n"
        << (preview ? L"Предпросмотр"
            : DesktopHost::valid(shell, window)
                ? (shell.raised ? L"Рабочий стол · Progman / Layered"
                                : L"Рабочий стол · WorkerW")
                : L"Нет подключения к рабочему столу")
        << L"\n"
        << (gpu ? gpu->adapter : L"Обои не запущены") << (gpu ? L"  " + to_wstring(gpu->W) + L" × " + to_wstring(gpu->H) : L"") << L"\nРабочий набор: "
        << p.WorkingSetSize << L" байт\nPrivate Bytes: " << p.PrivateUsage
        << L" байт\nЧастота: " << fixed << setprecision(1) << fps << L" FPS\n"
        << root.wstring();
    MessageBoxW(form, msg.str().c_str(), L"Диагностика", MB_OK);
    break;
  }
  }
  dirty = true;
  save();
  update();
}
LRESULT CALLBACK proc(HWND h, UINT u, WPARAM w, LPARAM l) {
  switch (u) {
  case WM_CREATE:
    for (int i = 0; i < 4; i++)
      fonts[i] =
          CreateFont(-px(i==3?21:i == 2   ? 26
                         : i == 1 ? 13
                                  : 15),
                     0, 0, 0, i >= 2 ? 700 : 500, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    auto dc = BeginPaint(h, &ps);
    paint(dc);
    EndPaint(h, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_LBUTTONDOWN:
    clicked(LOWORD(l), HIWORD(l));
    return 0;
  case WM_SIZE:
    if(w==SIZE_MINIMIZED){finish();cards.clear();vector<BYTE>().swap(thumb);}
    else if(form && thumb.empty())refresh();
    return 0;
  case WM_TIMER:
    if(w==71){if(IsIconic(h)||now()-started>=.245)finish();update();}
    return 0;
  case WM_KEYDOWN:
    if(drag<0){
      if(w==VK_LEFT||w==VK_RIGHT)step(w==VK_LEFT?-1:1);
      if(w==VK_ESCAPE && page){transition();page=0;update();}
    }
    return 0;
  case WM_MOUSEWHEEL:
    if(drag<0)step(short(HIWORD(w))>0?-1:1);
    return 0;
  case WM_MOUSELEAVE:
    hover=0;update();return 0;
  case WM_MOUSEMOVE:{
    if(drag>=0){adjust(short(LOWORD(l)));return 0;}
    TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};TrackMouseEvent(&track);
    int id=0;
    for(auto& hit:hits)if(PtInRect(&hit.rect,{short(LOWORD(l)),short(HIWORD(l))}))id=hit.id;
    if(id)SetCursor(LoadCursor(nullptr,IDC_HAND));
    if(hover!=id){hover=id;update();}
    return 0;
  }
  case WM_LBUTTONUP:
    if (drag >= 0) {
      drag = -1;
      ReleaseCapture();
      save();
    }
    return 0;
  case WM_CAPTURECHANGED:
    if(drag>=0)save();
    drag = -1;
    break;
  case WM_DROPFILES: {
    wchar_t path[32768];
    auto drop = (HDROP)w;
    if (DragQueryFile(drop, 0, path, 32768))
      importFolder(path);
    DragFinish(drop);
    return 0;
  }
  case WM_CLOSE:
    DestroyWindow(h);
    return 0;
  case WM_DESTROY:
    finish();cards.clear();hits.clear();hover=page=tab=0;drag=-1;
    for (auto f : fonts)
      DeleteObject(f);
    vector<BYTE>().swap(thumb);
    form = nullptr;
    return 0;
  }
  return DefWindowProc(h, u, w, l);
}
} // namespace UI
void refreshList() {
  if (form) {
    UI::tab=0;UI::cards.clear();UI::refresh();
    update();
  }
}
void openForm() {
  if (!form) {
    UI::scale = min(GetDpiForSystem() / 96.f,
                    (GetSystemMetrics(SM_CYSCREEN) - 100) / float(UI::height));
    UI::scale=min(UI::scale,(GetSystemMetrics(SM_CXSCREEN)-36)/float(UI::width));
    UI::refresh();
    RECT r = UI::rect(0, 0, UI::width, UI::height);
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectExForDpi(&r, style, FALSE, WS_EX_ACCEPTFILES,
                             GetDpiForSystem());
    form =
        CreateWindowExW(WS_EX_ACCEPTFILES, L"FW.Options", L"FrostWall", style,
                        (GetSystemMetrics(SM_CXSCREEN) - r.right + r.left) / 2,
                        (GetSystemMetrics(SM_CYSCREEN) - r.bottom + r.top) / 2,
                        r.right - r.left, r.bottom - r.top, 0, 0, inst, 0);
    BOOL yes = 1;
    DwmSetWindowAttribute(form, 20, &yes, sizeof yes);
    DragAcceptFiles(form, TRUE);
  }
  ShowWindow(form, SW_RESTORE);
  SetForegroundWindow(form);
  UpdateWindow(form);
}





