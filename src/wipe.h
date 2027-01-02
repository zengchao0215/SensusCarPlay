#pragma once
// Everything the app has written on the radio: reports, the keys of paired phones, and the
// piece of the map that 0.2.x kept. Only files in the app's own data folder.
namespace wipe {
// How many files could not be deleted
static unsigned run(const wchar_t *base) {
    static WIN32_FIND_DATAW entry;
    static wchar_t path[600];
    unsigned left=0;
    wsprintfW(path,L"%sdata\\*",base);
    HANDLE h=FindFirstFileW(path,&entry);
    if(h==INVALID_HANDLE_VALUE) return 0;
    do {
        if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) continue;
        // Until the driver display is the car's again, the next start needs to know.
        const wchar_t *keep=L"plane.own"; unsigned i=0;
        while(keep[i] && entry.cFileName[i]==keep[i]) ++i;
        if(!keep[i] && !entry.cFileName[i]) continue;
        // The switch in the settings is not a thing written about anybody: autostart, autostart-try, autostart-ok
        const wchar_t *stay=L"autostart"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i]) continue;
        stay=L"music-old"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i]) continue;
        stay=L"tile-video"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i] && !entry.cFileName[i]) continue;
        stay=L"map-only"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i] && !entry.cFileName[i]) continue;
        stay=L"theme"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i] && !entry.cFileName[i]) continue;
        stay=L"map-view"; i=0;
        while(stay[i] && entry.cFileName[i]==stay[i]) ++i;
        if(!stay[i] && !entry.cFileName[i]) continue;
        wsprintfW(path,L"%sdata\\%s",base,entry.cFileName);
        if(!DeleteFileW(path)) ++left;
    } while(FindNextFileW(h,&entry));
    FindClose(h);
    return left;
}
}
