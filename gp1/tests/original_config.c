/* original_config TEMPLATE FOLDER: damaged GPOLICE.CFG files are set aside, sound ones are left alone. */
#include "original_config.h"
#ifdef _WIN32
#include <direct.h>
#define make_folder(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_folder(p) mkdir(p,0700)
#endif
#include <stdlib.h>
static char folder[PATH_MAX],text[8192];static size_t length;static int failures;
static char *in(const char *name){static char path[2][PATH_MAX+40];static int turn;turn^=1;snprintf(path[turn],sizeof path[turn],"%s" GP_ORIGINAL_CONFIG_SEPARATOR "%s",folder,name);return path[turn];}
static void put(const char *name,const char *data,size_t n){FILE *f=fopen(in(name),"wb");if(!f||fwrite(data,1,n,f)!=n)failures++;if(f)fclose(f);}
static int holds(const char *name,const char *data,size_t n){static char got[16384];FILE *f=fopen(in(name),"rb");if(!f)return 0;size_t m=fread(got,1,sizeof got,f);fclose(f);return m==n&&!memcmp(got,data,n);}
static void check(const char *what,const char *name,const char *data,size_t n,int safe) {
    char kept[64];snprintf(kept,sizeof kept,"%s.damaged",name);remove(in(name));remove(in(kept));put(name,data,n);
    int ok=gp_original_config_prepare(folder)==1&&holds(safe?name:kept,data,n);
    FILE *other=fopen(in(safe?kept:name),"rb");if(other){fclose(other);ok=0;}
    printf("%s %s\n",ok?"ok  ":"FAIL",what);failures+=!ok;remove(in(name));remove(in(kept));
}
static size_t lines(int n){size_t i=0;while(n&&i<length)if(text[i++]=='\n')n--;return i;}
int main(int argc,char **argv) {
    if(argc!=3)return 64;
    FILE *f=fopen(argv[1],"rb");if(!f)return 65;length=fread(text,1,sizeof text,f);fclose(f);
    make_folder(argv[2]);
#ifdef _WIN32
    /* The form the game passes. */
    char full[MAX_PATH];if(!_fullpath(full,argv[2],sizeof full))return 66;
    snprintf(folder,sizeof folder,"\\\\?\\%s",full);
#else
    snprintf(folder,sizeof folder,"%s",argv[2]);
#endif
    static char data[16384];const char *name="GPOLICE.CFG";
    if(!gp_original_config_prepare(folder)){puts("FAIL no file");failures++;}
    check("the shipped file",name,text,length,1);
    check("without its last line end",name,text,length-1,1);
    check("72 lines",name,text,lines(72),1);
    check("71 lines",name,text,lines(71),0);
    check("half a file",name,text,length/2,0);
    check("empty",name,text,0,0);
    memset(data,0xff,length);check("junk",name,data,length,0);
    memset(data,0,length);check("zeros",name,data,length,0);
    size_t head=lines(5);memcpy(data,text,head);memset(data+head,'x',95);data[head+95]='\n';memcpy(data+head+96,text+head,length-head);
    check("a line of 95 characters",name,data,length+96,0);
    memcpy(data,text,length);memset(data+length,'x',150);data[length+150]='\n';check("a long line the game never reads",name,data,length+151,1);
    size_t n=0;for(size_t i=0;i<length;i++){if(text[i]=='\n')data[n++]='\r';data[n++]=text[i];}check("Windows line ends",name,data,n,1);
    char *size=strstr(text,"_Resolution"),*equals=size?strchr(size,'='):NULL;if(!equals){puts("FAIL no screen size in the template");return 1;}
    size_t at=(size_t)(equals-text),end=at+strcspn(equals,"\n");
    memcpy(data,text,at);memcpy(data+at,text+end,length-end);check("a screen size without its value",name,data,length-(end-at),0);
    memcpy(data,text,at+2);memcpy(data+at+2,text+end,length-end);check("an empty screen size",name,data,length-(end-at-2),0);
#ifndef _WIN32
    check("another spelling of the name","GPolice.cfg",text,length/2,0);
#endif
    put("GPOLICE.CFG.damaged","older",5);put(name,text,length/2);
    if(!gp_original_config_prepare(folder)||!holds("GPOLICE.CFG.damaged",text,length/2)){puts("FAIL replaces an older copy");failures++;}
    remove(in("GPOLICE.CFG.damaged"));
    printf("%d failures\n",failures);return failures!=0;
}
