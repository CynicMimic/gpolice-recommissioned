/* A GPOLICE.CFG that the original reader cannot survive is set aside.
 *
 * The 1997 reader (0x0041d9d4) copies each line into 100 bytes until it meets a
 * line end and never looks for the end of the file. A file cut short, for
 * example by a power failure while it was written, therefore sends it through
 * memory until the game crashes, on every start. So does a Resolution line
 * without its value, because the reader copies from the "=" it expects there.
 * Files of 72 lines and more are read safely; the game writes 84. With no file
 * it writes a new one. */
#ifndef GP_ORIGINAL_CONFIG_H
#define GP_ORIGINAL_CONFIG_H
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "host_path_io.h"
#ifdef _WIN32
#include "../../shared/windows_replace.h"
/* The saves folder arrives as \\?\C:\..., where Windows accepts no forward slash. */
#define GP_ORIGINAL_CONFIG_SEPARATOR "\\"
#else
#define GP_ORIGINAL_CONFIG_SEPARATOR "/"
#include <dirent.h>
#include <strings.h>
#endif
enum { GP_ORIGINAL_CONFIG_LINES=72, GP_ORIGINAL_CONFIG_READ=84, GP_ORIGINAL_CONFIG_WIDTH=80 };

/* Returns 1 for a file the original reader can take, else 0 with the reason. */
static int gp_original_config_safe(FILE *file,char *why,size_t size) {
    char text[GP_ORIGINAL_CONFIG_WIDTH+1];int lines=0,width=0;
    for(int c;lines<GP_ORIGINAL_CONFIG_READ&&(c=fgetc(file))!=EOF;) {
        if(c=='\n'){
            text[width]=0;lines++;width=0;
            const char *key=strstr(text,"_Resolution"),*value=key?strchr(key,'='):NULL;
            if(key&&(!value||strlen(value)<3||strlen(value)>24)){snprintf(why,size,"line %d has no screen size",lines);return 0;}
        }else if(c!='\r'){
            text[width]=(char)c;
            if(++width>=GP_ORIGINAL_CONFIG_WIDTH){snprintf(why,size,"line %d is too long",lines+1);return 0;}
        }
    }
    if(lines<GP_ORIGINAL_CONFIG_LINES){snprintf(why,size,"it ends after %d complete lines",lines);return 0;}
    return 1;
}
/* Returns 0 only if a damaged file is still in the way. */
static int gp_original_config_prepare(const char *saves) {
    char path[PATH_MAX],kept[PATH_MAX],why[80];const char *name="GPOLICE.CFG";
#ifndef _WIN32
    char found[NAME_MAX+1];DIR *directory=opendir(saves);if(!directory)return 1;
    int seen=0;for(struct dirent *e;!seen&&(e=readdir(directory));)if(!strcasecmp(e->d_name,name)){snprintf(found,sizeof found,"%s",e->d_name);seen=1;}
    closedir(directory);if(!seen)return 1;
    name=found;
#endif
    int n=snprintf(path,sizeof path,"%s" GP_ORIGINAL_CONFIG_SEPARATOR "%s",saves,name),m=snprintf(kept,sizeof kept,"%s" GP_ORIGINAL_CONFIG_SEPARATOR "%s.damaged",saves,name);
    if(n<0||m<0||(size_t)n>=sizeof path||(size_t)m>=sizeof kept)return 1;
    FILE *file=gp_host_fopen(path,"rb");if(!file)return 1;
    int safe=gp_original_config_safe(file,why,sizeof why);fclose(file);if(safe)return 1;
#ifdef _WIN32
    wchar_t *from=gp_host_wide_path(path),*to=gp_host_wide_path(kept);
    int moved=from&&to&&gp_move_file(from,to,MOVEFILE_REPLACE_EXISTING);free(from);free(to);
#else
    int moved=!rename(path,kept);
#endif
    fprintf(stderr,moved?"[settings] %s was damaged (%s). It is kept as %s.damaged, and the game starts with the default settings.\n":
        "[settings] %s is damaged (%s) and could not be renamed to %s.damaged. Remove it and start again.\n",name,why,name);
    return moved;
}
#endif
