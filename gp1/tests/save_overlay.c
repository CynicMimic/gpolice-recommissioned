#define _GNU_SOURCE
#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
#define BAD UINT32_MAX
static uint32_t buf,count,findbuf;
static uint32_t call(const char *name,int n,uint32_t *args){return hle_call_guest(hle_resolve(name),n,args);}
static uint32_t str(const char *s){return hle_guest_strdup(s);}
static uint32_t one(const char *fn,const char *p){uint32_t a=str(p);return call(fn,1,&a);}
static uint32_t move(const char *a,const char *b){uint32_t v[]={str(a),str(b)};return call("MoveFileA",2,v);}
static uint32_t attr(const char *p,uint32_t flags){uint32_t v[]={str(p),flags};return call("SetFileAttributesA",2,v);}
static uint32_t create_dir(const char *p){uint32_t v[]={str(p),0};return call("CreateDirectoryA",2,v);}
static uint32_t open_guest(const char *p,uint32_t access,uint32_t disp){uint32_t v[]={str(p),access,3,0,disp,0,0};return call("CreateFileA",7,v);}
static void close_guest(uint32_t h){assert(call("CloseHandle",1,&h));}
static void write_guest(const char *p,const char *s,uint32_t disp){uint32_t h=open_guest(p,0x40000000,disp);assert(h!=BAD);memcpy(hle_ptr(buf),s,strlen(s));uint32_t v[]={h,buf,(uint32_t)strlen(s),count,0};assert(call("WriteFile",5,v)&&MEM32(count)==strlen(s));close_guest(h);}
static void expect_guest(const char *p,const char *s){uint32_t h=open_guest(p,0x80000000,3);if(h==BAD)fprintf(stderr,"Missing expected guest file %s, error %u\n",p,hle_get_last_error());assert(h!=BAD);memset(hle_ptr(buf),0,256);uint32_t v[]={h,buf,255,count,0};assert(call("ReadFile",5,v));if(MEM32(count)!=strlen(s)||strcmp(hle_ptr(buf),s))fprintf(stderr,"Guest file %s: expected %s, got %s (%u bytes)\n",p,s,(char*)hle_ptr(buf),MEM32(count));assert(MEM32(count)==strlen(s)&&!strcmp(hle_ptr(buf),s));close_guest(h);}
static int listed(const char *pattern,const char *name){uint32_t v[]={str(pattern),findbuf};uint32_t h=call("FindFirstFileA",2,v);if(h==BAD)return 0;int found=0;do{const char *n=hle_ptr(findbuf+44);assert(strcasecmp(n,".hle-overlay"));if(!strcasecmp(n,name))found=1;v[0]=h;}while(call("FindNextFileA",2,v));assert(call("FindClose",1,&h));return found;}
static void missing(const char *p){assert(one("GetFileAttributesA",p)==BAD);assert(open_guest(p,0x80000000,3)==BAD);uint32_t v[]={str(p),0};assert(call("_lopen",2,v)==BAD);v[1]=findbuf;uint32_t h=call("FindFirstFileA",2,v);assert(h==BAD);}
static void write_host(const char *p,const char *s){FILE*f=fopen(p,"w");assert(f);assert(fputs(s,f)>=0);assert(!fclose(f));}
static void expect_host(const char *p,const char *s){char b[256]={0};FILE*f=fopen(p,"r");assert(f);assert(fread(b,1,sizeof b-1,f)==strlen(s));assert(!strcmp(b,s));fclose(f);}
static void path(char *out,size_t n,const char *root,const char *rel){assert(snprintf(out,n,"%s/%s",root,rel)<(int)n);}
static void remove_fixture(const char *p){struct stat st;assert(!lstat(p,&st));if(S_ISDIR(st.st_mode)){DIR*d=opendir(p);assert(d);struct dirent*e;while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;char q[2048];path(q,sizeof q,p,e->d_name);remove_fixture(q);}closedir(d);assert(!rmdir(p));}else assert(!unlink(p));}
struct preserved {
    char path[2048];
    struct stat before;
    const char *contents;
};
static struct preserved preserved[16];
static size_t preserved_count;

static void remember(const char *p, const char *contents) {
    assert(preserved_count < sizeof preserved / sizeof preserved[0]);
    struct preserved *entry = &preserved[preserved_count++];
    size_t length = strlen(p);
    assert(length < sizeof entry->path);
    memcpy(entry->path, p, length + 1);
    assert(!lstat(entry->path, &entry->before));
    entry->contents = contents;
}

static void verify_originals(void){for(size_t i=0;i<preserved_count;i++){struct preserved*x=&preserved[i];struct stat st;assert(!lstat(x->path,&st));assert(st.st_dev==x->before.st_dev&&st.st_ino==x->before.st_ino&&st.st_mode==x->before.st_mode&&st.st_size==x->before.st_size&&st.st_mtim.tv_sec==x->before.st_mtim.tv_sec&&st.st_mtim.tv_nsec==x->before.st_mtim.tv_nsec);if(x->contents)expect_host(x->path,x->contents);}}
int main(void){
    char fixture[]="/tmp/gp-save-overlay-XXXXXX",base[1024],save[1024],originals[1024],p[2048],q[2048],cfg[2048],resolved[2048];
    assert(mkdtemp(fixture));path(base,sizeof base,fixture,"data");path(save,sizeof save,fixture,"saves");path(originals,sizeof originals,fixture,"originals");assert(!mkdir(base,0700)&&!mkdir(save,0700)&&!mkdir(originals,0700));
    path(cfg,sizeof cfg,originals,"original.cfg");write_host(cfg,"original");remember(cfg,"original");path(p,sizeof p,base,"GPOLICE.CFG");assert(!symlink(cfg,p));remember(p,"original");
    const char *files[]={"RES.RDR","readonly.cfg","attrs.cfg","truncate.cfg","rollback.cfg","write.cfg"};
    const char *contents[]={"resource","readonly","attrs","truncate","rollback","write-original"};
    for(int i=0;i<6;i++){path(p,sizeof p,base,files[i]);write_host(p,contents[i]);if(i==1||i==2)assert(!chmod(p,0444));remember(p,contents[i]);}
    const char *dirs[]={"dir","empty","full"};for(int i=0;i<3;i++){path(p,sizeof p,base,dirs[i]);assert(!mkdir(p,0755));}
    path(p,sizeof p,base,"dir/CHILD.TXT");write_host(p,"child");remember(p,"child");path(p,sizeof p,base,"full/KEEP.TXT");write_host(p,"keep");remember(p,"keep");
    for(int i=0;i<3;i++){path(p,sizeof p,base,dirs[i]);remember(p,NULL);}remember(base,NULL);
    recomp_host_init();hle_set_drive('C',base);hle_set_drive('D',base);hle_set_overlay(base,save);assert(!chdir(base));buf=hle_va(hle_alloc(256));count=hle_va(hle_alloc(4));findbuf=hle_va(hle_alloc(320));
    write_guest("write.cfg","write-private",2);expect_guest("C:\\write.cfg","write-private");assert(hle_host_path("write.cfg",resolved,sizeof resolved)&&!strncmp(resolved,save,strlen(save)));
    expect_guest("res.RDR","resource");assert(open_guest("res.rdr",0x40000000,1)==BAD);
    assert(one("DeleteFileA","gpolice.cfg"));missing("C:\\GPOLICE.CFG");assert(!listed("*.*","GPOLICE.CFG"));verify_originals();
    hle_set_overlay(base,save);missing("gpolice.cfg");write_guest("gpolice.cfg","private",1);expect_guest("C:\\GPOLICE.CFG","private");assert(listed("*.*","gpolice.cfg"));
    assert(one("DeleteFileA","GPOLICE.CFG"));missing("gpolice.cfg");write_guest("C:\\gpolice.cfg","replacement",1);
    assert(move("gpolice.cfg","Renamed.cfg"));missing("gpolice.cfg");expect_guest("renamed.cfg","replacement");assert(!move("renamed.cfg","RES.RDR"));expect_guest("renamed.cfg","replacement");expect_guest("res.rdr","resource");
    assert(!move("missing.cfg","uncreated.cfg"));missing("uncreated.cfg");assert(!move("Renamed.cfg","missing-parent\\new.cfg"));missing("missing-parent");expect_guest("Renamed.cfg","replacement");
    assert(move("res.rdr","ResourceNew.rdr"));missing("RES.RDR");expect_guest("resourcenew.RDR","resource");assert(!listed("*.*","RES.RDR"));assert(listed("*.*","ResourceNew.rdr"));
    assert(move("readonly.cfg","ReadonlyMoved.cfg"));missing("readonly.cfg");expect_guest("readonlymoved.cfg","readonly");assert(!one("DeleteFileA","ReadonlyMoved.cfg"));assert(attr("ReadonlyMoved.cfg",0x80));assert(one("DeleteFileA","ReadonlyMoved.cfg"));
    uint32_t of=hle_va(hle_alloc(136)),v[]={str("dir\\child.txt"),of,0x200};assert(call("OpenFile",3,v)!=BAD);missing("dir\\CHILD.TXT");assert(!listed("dir\\*.*","CHILD.TXT"));assert(one("RemoveDirectoryA","dir"));missing("dir");assert(create_dir("dir"));missing("dir\\child.txt");write_guest("dir\\private.txt","private-child",1);assert(!one("RemoveDirectoryA","dir"));assert(one("DeleteFileA","dir\\private.txt"));assert(one("RemoveDirectoryA","dir"));
    assert(create_dir("newdir"));assert(hle_host_path("newdir",resolved,sizeof resolved));assert(!chdir(resolved));write_guest("local.txt","relative-private",1);expect_guest("C:\\newdir\\local.txt","relative-private");assert(listed("*.*","local.txt"));assert(move("local.txt","moved.txt"));missing("local.txt");assert(one("DeleteFileA","moved.txt"));assert(!chdir(base));assert(one("RemoveDirectoryA","newdir"));
    assert(attr("attrs.cfg",0x80));write_guest("attrs.cfg","private-attrs",2);assert(attr("attrs.cfg",1));assert(open_guest("attrs.cfg",0x40000000,3)==BAD);assert(!one("DeleteFileA","attrs.cfg"));assert(attr("attrs.cfg",0x80));assert(one("DeleteFileA","attrs.cfg"));missing("attrs.cfg");
    assert(open_guest("truncate.cfg",0x80000000,5)==BAD);expect_guest("truncate.cfg","truncate");uint32_t h=open_guest("truncate.cfg",0x40000000,5);assert(h!=BAD);close_guest(h);expect_guest("truncate.cfg","");
    assert(move("empty","EmptyMoved"));missing("empty");assert(one("GetFileAttributesA","EmptyMoved")&0x10);assert(!move("full","FullMoved"));missing("FullMoved");expect_guest("full\\keep.txt","keep");
    /* Existing overlay aliases must never make the originals writable. */
    path(p,sizeof p,save,"Escape.cfg");assert(!symlink(cfg,p));path(q,sizeof q,save,"EscapeDir");assert(!symlink(originals,q));hle_path_changed();assert(open_guest("Escape.cfg",0x40000000,2)==BAD);assert(!one("DeleteFileA","Escape.cfg"));assert(open_guest("EscapeDir\\original.cfg",0x40000000,2)==BAD);assert(!attr("Escape.cfg",1));assert(!move("Escape.cfg","EscapeMoved.cfg"));missing("EscapeMoved.cfg");assert(!unlink(p)&&!unlink(q));
    path(p,sizeof p,save,"Hard.cfg");assert(!link(cfg,p));hle_path_changed();assert(open_guest("Hard.cfg",0x40000000,2)==BAD);assert(!one("DeleteFileA","Hard.cfg"));assert(!attr("Hard.cfg",1));assert(!unlink(p));hle_path_changed();
    /* Handle-based timestamp changes cannot change a read-only base handle. */
    h=open_guest("rollback.cfg",0x80000000,3);assert(h!=BAD);uint32_t stamp=hle_va(hle_alloc(8));MEM32(stamp)=0;MEM32(stamp+4)=0;uint32_t tv[]={h,0,0,stamp};assert(!call("SetFileTime",4,tv));close_guest(h);
    /* A failed source whiteout must roll back the already copied destination. */
    path(p,sizeof p,save,".hle-overlay/deleted/rollback.cfg");write_host(p,"block marker directory");hle_path_changed();assert(!move("rollback.cfg","RollbackNew.cfg"));missing("RollbackNew.cfg");expect_guest("rollback.cfg","rollback");assert(!unlink(p));hle_path_changed();
    /* Outside-root writes and overlong components fail without touching files. */
    char zpath[2200];snprintf(zpath,sizeof zpath,"Z:%s",cfg);assert(open_guest(zpath,0x40000000,2)==BAD);assert(!one("DeleteFileA",zpath));char longname[300];memset(longname,'x',sizeof longname-1);longname[sizeof longname-1]=0;assert(open_guest(longname,0x40000000,2)==BAD);
    hle_set_overlay(base,save);missing("gpolice.cfg");missing("res.rdr");missing("dir\\child.txt");assert(!listed("*.*",".hle-overlay"));expect_guest("Renamed.cfg","replacement");verify_originals();
    hle_set_overlay(NULL,NULL);assert(!chdir("/"));remove_fixture(fixture);
    puts("Overlay preservation passed: base and private deletes/recreate/renames, persistent tombstones, enumeration, readonly attributes, truncation, relative cwd, rollback, and symlink/hardlink defenses; original contents, inodes, modes and modification times unchanged");return 0;
}
