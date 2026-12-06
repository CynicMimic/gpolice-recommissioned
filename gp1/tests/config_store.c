#define _POSIX_C_SOURCE 200809L
#include "config_store.h"
#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
static char path[4096],error[512];
static const char original[]="\xef\xbb\xbf; retained opening\r\n[Native]\r\nConfigVersion = 1\r\n\r\n[Mouse]\r\n  SensitivityX\t= 100  ; x comment\r\nSensitivityY=75 # y comment\r\nInvertY=false\r\n";
static void write_file(const char *text){FILE *f=fopen(path,"w");assert(f);assert(fputs(text,f)>=0);assert(!fclose(f));}
static char *read_file(void){FILE *f=fopen(path,"r");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>=0);rewind(f);char *p=malloc((size_t)n+1);assert(p);assert(fread(p,1,(size_t)n,f)==(size_t)n);p[n]=0;fclose(f);return p;}
static void load(GPConfig *c){assert(!gp_config_read(c,path,error,sizeof error));}
static void unchanged(const char *text){char *p=read_file();assert(!strcmp(text,p));free(p);}
int main(void){
    char directory[]="/tmp/gp-config-store-XXXXXX";assert(mkdtemp(directory));snprintf(path,sizeof path,"%s/GPoliceNative.ini",directory);
    write_file(original);assert(!chmod(path,0600));GPConfig base,next,sentinel;load(&base);memset(&sentinel,0x5a,sizeof sentinel);next=sentinel;
    GPConfigChange change[]={ {"Mouse","SensitivityX","110"},{"MouseBindings","Fire","3"} };
    assert(!gp_config_store(path,&base,change,2,&next,error,sizeof error));
    char *text=read_file();assert(strstr(text,"\xef\xbb\xbf; retained opening\r\n"));assert(strstr(text,"  SensitivityX\t= 110  ; x comment\r\n"));assert(strstr(text,"SensitivityY=75 # y comment\r\n"));free(text);
    assert(gp_config_int(&next,"Mouse","SensitivityX")==110&&gp_config_int(&next,"MouseBindings","Fire")==3);
    struct stat st;assert(!stat(path,&st)&&(st.st_mode&0777)==0600);
    load(&base);char *before=read_file();struct stat old;assert(!stat(path,&old));
    assert(!gp_config_store(path,&base,NULL,0,&next,error,sizeof error));assert(!stat(path,&st)&&st.st_ino==old.st_ino);unchanged(before);free(before);
    /* An unrelated editor change is merged and its exact text survives. */
    write_file("[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=110\nSensitivityY = 245 ; edited outside\n");
    change[0].value="120";assert(!gp_config_store(path,&base,change,1,&next,error,sizeof error));
    assert(gp_config_int(&next,"Mouse","SensitivityY")==245);text=read_file();assert(strstr(text,"SensitivityY = 245 ; edited outside\n"));free(text);
    /* A touched field changed outside the menu: no partial write or output. */
    before=read_file();next=sentinel;change[0].value="130";
    assert(gp_config_store(path,&base,change,1,&next,error,sizeof error)<0&&strstr(error,"outside"));unchanged(before);assert(!memcmp(&next,&sentinel,sizeof next));free(before);
    load(&base);before=read_file();change[0].value="999";
    assert(gp_config_store(path,&base,change,1,&next,error,sizeof error)<0);unchanged(before);
    change[0].value="130";change[1]=change[0];assert(gp_config_store(path,&base,change,2,&next,error,sizeof error)<0);unchanged(before);
    int lock=open(path,O_RDONLY);assert(lock>=0&&!flock(lock,LOCK_EX));assert(gp_config_store(path,&base,change,1,&next,error,sizeof error)<0);unchanged(before);close(lock);free(before);
    /* Missing option and missing final newline are both handled. */
    write_file("[Native]\nConfigVersion=1\n; final comment");load(&base);change[0]=(GPConfigChange){"Mouse","InvertY","true"};
    assert(!gp_config_store(path,&base,change,1,&next,error,sizeof error));assert(gp_config_int(&next,"Mouse","InvertY"));
    text=read_file();assert(strstr(text,"; final comment\n\n[Mouse]\nInvertY = true\n"));free(text);
    char link[4096];snprintf(link,sizeof link,"%s/link.ini",directory);assert(!symlink(path,link));
    assert(gp_config_store(link,&next,change,1,&base,error,sizeof error)<0);assert(!unlink(link));
    assert(!unlink(path));DIR *d=opendir(directory);assert(d);struct dirent *entry;
    while((entry=readdir(d)))assert(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."));closedir(d);assert(!rmdir(directory));
    puts("PASS: native INI comment/format/BOM/CRLF/mode preservation, external-edit merge/conflict, atomic validation, no-op, locks, missing keys, symlink rejection and temporary cleanup");
}
