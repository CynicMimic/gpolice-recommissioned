#include "debug_tools.hpp"
#include <algorithm>
#include <cerrno>
#include <fstream>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include "platform/windows_host_file.hpp"
#else
#include <sys/stat.h>
#include <unistd.h>
#endif
using namespace woj::debug;

#ifndef _WIN32
// Only this check executable links the wrapper. Let the real temporary
// file receive a short write before simulating an exhausted destination.
namespace {
ssize_t remaining=-1;
bool exhausted=false;
template<typename Save>
bool out_of_space(ssize_t bytes,Save save) {
    exhausted=false;
    remaining=bytes;
    try {save();}
    catch(const std::runtime_error&) {
        remaining=-1;
        return exhausted;
    }
    remaining=-1;
    return false;
}
}
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" ssize_t __wrap_write(int fd,const void* data,size_t count) {
    if(remaining<0 || !count)return __real_write(fd,data,count);
    if(!remaining){exhausted=true;errno=ENOSPC;return -1;}
    auto n=__real_write(fd,data,std::min(count,size_t(remaining)));
    if(n>0)remaining-=n;
    return n;
}
#endif

int main(int argc,char** argv) {
    if(argc>2)return 2;
    int checks=0;
    auto check=[&](bool b,const char* m){if(!b)throw std::runtime_error(m);++checks;};
    SavedGame s;s.completed=1;s.created="2026-11-28 12:00:00";
    if(argc==2){write_save(std::filesystem::absolute(std::filesystem::u8path(argv[1])),s);return 0;}
    auto encoded=save_text(s);auto restored=parse_save(encoded);
    check(save_text(restored)==encoded && restored.next_mission()==2,"mission 1 resumes at mission 2");
    check(!restored.profile && restored.effective_profile().difficulty==1 && restored.effective_profile().selected_story==2,"legacy save imports a Normal profile");
    auto profiled=s;profiled.profile=woj::campaign::Profile{};profiled.profile->new_game(2);profiled.profile->complete_story(1,true);
    const auto profile_text=save_text(profiled);const auto profile_read=parse_save(profile_text);
    check(profile_text.find("woj-campaign 2\n")==0 && profile_read.profile && profile_read.profile->difficulty==2,"version2 preserves difficulty");
    check(woj::campaign::encode(*profile_read.profile)==woj::campaign::encode(*profiled.profile),"version2 preserves unlocks and progress");
    profiled.profile->selected_story=1;
    check(parse_save(save_text(profiled)).next_mission()==1,"profile-selected replay mission is authoritative");
    profiled.profile->complete_story(30,true);
    check(parse_save(save_text(profiled)).next_mission()==31,"profile final completion resumes at Credits route");
    check(parse_save(save_text(profiled)).profile->last_completed==30,"actual last completion persists separately from selection");
    SavedGame fresh;fresh.created=s.created;fresh.completed=0;fresh.profile=woj::campaign::Profile{};fresh.profile->new_game(1);
    check(parse_save(save_text(fresh)).next_mission()==1,"started campaign can be saved before first completion");
    woj::campaign::Performance record;record.seconds(123);fresh.profile->record_story(1,record);
    auto performance_save=save_text(fresh);
    check(performance_save.size()<4096 && parse_save(performance_save).profile->performance[30].seconds()==123,"performance table fits checksummed save container");
    auto reject=[&](const std::string& text) {try{parse_save(text);}catch(const std::exception&){return true;}return false;};
    check(reject(encoded.substr(0,encoded.size()-1)),"truncation refused");
    auto corrupt=encoded;corrupt[corrupt.find("completed 1")+10]='2';check(reject(corrupt),"corruption refused");
    auto wrong=s;wrong.completed=0;check(reject(save_text(wrong)),"zero completed mission refused");
    wrong.completed=31;check(reject(save_text(wrong)),"mission 31 refused");
    wrong.completed=-1;check(reject(save_text(wrong)),"negative mission refused");
    wrong=s;wrong.created="not a date";check(reject(save_text(wrong)),"invalid date refused");
    check(reject(encoded+"extra\n"),"trailing data refused");
    check(reject(std::string(4097,'x')),"oversize refused");
    check(reject("woj-save 1\n"),"old mid-mission save disabled");
    auto final=s;final.completed=30;
    check(parse_save(save_text(final)).next_mission()==30,"completed campaign never selects nonexistent mission 31");
    check(save_slot(5).filename()=="campaign-5.wojsave","campaign filenames separate from retired snapshots");
    bool refused=false;try{save_slot(6);}catch(const std::exception&){refused=true;}
    check(refused,"slot bounds");
#ifdef _WIN32
    const auto pid=GetCurrentProcessId();
#else
    const auto pid=getpid();
#endif
    const auto dir=std::filesystem::temp_directory_path()/("woj-save-check-"+std::to_string(pid));
    const auto path=dir/std::filesystem::u8path(u8"ulozeni-příliš.wojsave");
    write_save(path,s);check(save_text(read_save(path))==encoded,"file roundtrip");
    auto second=s;second.completed=2;write_save(path,second);
    auto backup=path;backup+=".bak";
    check(save_text(read_save(backup))==encoded,"overwrite retains backup");
    check(save_text(read_save(path))==save_text(second),"new slot committed");
    wrong=s;wrong.completed=0;try{write_save(path,wrong);}catch(const std::exception&){}
    check(save_text(read_save(path))==save_text(second),"rejected write preserves old slot");
    const auto blocked=dir/"blocked";std::filesystem::create_directory(blocked);
    bool failed=false;try{write_save(blocked,s);}catch(const std::exception&){failed=true;}
    check(failed && std::filesystem::is_directory(blocked),"unwritable destination preserved");
#ifndef _WIN32
    const auto empty_slot=dir/"empty.wojsave";
    check(out_of_space(7,[&]{write_save(empty_slot,s);}) && !std::filesystem::exists(empty_slot),
          "partial first save not published");
    check(out_of_space(7,[&]{write_save(path,s);}) &&
          save_text(read_save(path))==save_text(second) && save_text(read_save(backup))==encoded,
          "partial backup leaves both generations intact");
    check(out_of_space(ssize_t(save_text(second).size())+7,[&]{write_save(path,s);}) &&
          save_text(read_save(path))==save_text(second) && save_text(read_save(backup))==save_text(second),
          "full destination after backup leaves two copies of the current slot");
#endif
    const auto quick=dir/"story-6.wojquick";
    QuickFlight q;
    q.checkpoint="start";q.journal.mission="key";q.journal.title="Live Export";
    q.journal.identity="Live Export | traffic 2";
    q.journal.entries.push_back({{},0,1.0,80,{{1,12}}});
    write_quick(quick,q);
    check(read_quick(quick).journal.entries.back().ammo==q.journal.entries.back().ammo,"field zero and pending editor change");
#ifndef _WIN32
    check(out_of_space(7,[&]{write_quick(quick,q);}) && read_quick(quick).checkpoint=="start",
          "partial quicksave preserves the existing checkpoint");
#endif
    q.journal.entries.front().in.hover_down=true;
    q.journal.entries.push_back({{},1,1.5,90,{}});
    q.journal.clip_end=1;q.checkpoint="next";
    write_quick(quick,q);
    check(demo_text(read_quick(quick).journal)==demo_text(q.journal) && read_quick(quick).checkpoint=="next","quicksave overwrite");
#ifndef _WIN32
    const auto pipe=dir/"blocked.wojsave";
    if(mkfifo(pipe.c_str(),0600)!=0)throw std::runtime_error("Cannot create private save FIFO");
    auto refused_io=[](auto operation) {
        try {operation();}catch(const std::runtime_error&){return true;}
        return false;
    };
    alarm(5); // Bound a regression where opening the FIFO waits for a writer.
    check(refused_io([&]{read_save(pipe);}) && refused_io([&]{read_quick(pipe);}),
          "campaign and quicksave reads reject a named pipe");
    check(refused_io([&]{write_save(pipe,s);}) && refused_io([&]{write_quick(pipe,q);}) &&
          std::filesystem::is_fifo(pipe),"campaign and quicksave writes preserve the pipe");
    const auto other=dir/"other.wojsave";
    write_save(other,s);
    const auto blocked_backup=other.string()+".bak";
    std::filesystem::rename(pipe,blocked_backup);
    check(refused_io([&]{write_save(other,second);}) && std::filesystem::is_fifo(blocked_backup) &&
          save_text(read_save(other))==encoded,"blocked backup preserves the campaign slot");
    alarm(0);
#endif
    q.journal.entries.front().in.pause=true;
    failed=false;try{write_quick(quick,q);}catch(const std::exception&){failed=true;}
    check(failed && read_quick(quick).checkpoint=="next","bad journal leaves the previous quicksave intact");
    failed=false;try{read_save(quick);}catch(const std::exception&){failed=true;}
    check(failed,"a quicksave cannot be used as a campaign slot");
    std::ofstream(quick,std::ios::app)<<"x";
    failed=false;try{read_quick(quick);}catch(const std::exception&){failed=true;}
    check(failed && save_text(read_save(path))==save_text(second),"damage rejected, campaign intact");
    write_save(path,s);
    check(save_text(read_save(path))==encoded && save_text(read_save(backup))==save_text(second),
          "campaign retry after freeing space");
    int temporary=0;for(const auto& f:std::filesystem::directory_iterator(dir))if(f.path().filename().u8string().find(".tmp")!=std::string::npos)++temporary;
    check(temporary==0,"no failed-write temporary leftovers");
    std::filesystem::remove_all(dir);
    std::cout<<checks<<" campaign and quicksave checks passed\n";
}
