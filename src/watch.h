#pragma once
// Coalesce a directory copy into one scan. Do not retain directory handles on exit.
struct PackWatcher {
 HANDLE watch=INVALID_HANDLE_VALUE;
 double due=0;
 ~PackWatcher(){if(watch!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(watch);}
 void start(){
  error_code ec;fs::create_directories(home/L"Wallpapers",ec);
  watch=FindFirstChangeNotificationW((home/L"Wallpapers").c_str(),TRUE,
    FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_SIZE);
  due=now()+(watch==INVALID_HANDLE_VALUE?6.:1.);
 }
 void poll(double t){
  if(watch!=INVALID_HANDLE_VALUE && WaitForSingleObject(watch,0)==WAIT_OBJECT_0){
   if(!FindNextChangeNotification(watch)){FindCloseChangeNotification(watch);watch=INVALID_HANDLE_VALUE;}
   due=t+.85;
  }
  if(!due||t<due||UI::drag>=0)return;
  bool fallback=watch==INVALID_HANDLE_VALUE;
  due=fallback?t+8.:0;
  auto old=library;auto focused=old.at(selection).id;
  int oldSelection=selection;
  try{
   libraryScan();
   if(fallback&&library.size()==old.size()&&equal(old.begin(),old.end(),library.begin(),[](auto&a,auto&b){return a.dir==b.dir&&a.title==b.title;})){selection=oldSelection;return;}
   int added=0;
   for(int i=0;i<int(library.size());++i){
     auto& m=library[i];if(m.id==focused)selection=i;
     if(none_of(old.begin(),old.end(),[&](auto& a){return a.id==m.id;}))++added;
   }
   if(added)status=L"Добавлено обоев: "+to_wstring(added)+L"   ·   Коллекция обновлена";
   else status=L"Коллекция обновлена   ·   "+to_wstring(library.size());
   if(form){UI::hits.clear();UI::cards.clear();if(!UI::matches(library[selection].id,UI::tab))UI::tab=0;
    if(!gameOpen)UI::refresh();update();}
  }catch(...){library=move(old);selection=oldSelection;due=t+3;}
 }
};
