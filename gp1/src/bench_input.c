/* ThinkPad T43 benchmark: per-frame log and scripted keyboard input.
 * See docs/T43-BENCHMARK.md for the formats and how play.sh bench uses them.
 *
 * The frame log observes every presented swap through gp_render_present_hook.
 * The script runs on its own thread and pushes ordinary SDL key events, so the
 * input reaches the game exactly as a keyboard would: through SDL's event
 * watch (DirectInput state in dinput.c) and the queued window messages. It
 * only reads presentation state; it never writes game memory. */
#include "bench_input.h"
#include "render/native_render.h"
#include "render/movie_frame.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_STEPS=512, NAME=40 };
typedef enum { S_MENU, S_TAP, S_DOWN, S_UP, S_SLEEP, S_UNTIL_GAME, S_SECTION, S_QUIT } step_kind;
typedef struct { step_kind kind; SDL_Scancode key; unsigned ms, every, timeout; char name[NAME]; } step;

static step steps[MAX_STEPS];
static unsigned step_count;
static FILE *frames;
static SDL_atomic_t section_index,movie_seen,game_frames,menu_frames,window_id,started,failed;
static SDL_atomic_t last_movie_ms,last_menu_ms;
static uint64_t first_present,previous_end,frequency,frame_number;
static unsigned long long previous_draws,previous_triangles,previous_packets;
static char sections[MAX_STEPS][NAME];
static unsigned section_count=1; /* 0 is "-" */

static double ms(uint64_t ticks){return frequency?(double)ticks*1000.0/(double)frequency:0;}
static unsigned now_ms(void){return (unsigned)SDL_GetTicks64();}

static void close_log(void){if(frames){fflush(frames);fclose(frames);frames=NULL;}}

static void push_key(SDL_Scancode sc,int down){
    SDL_Event e;SDL_zero(e);
    e.type=down?SDL_KEYDOWN:SDL_KEYUP;
    e.key.state=down?SDL_PRESSED:SDL_RELEASED;
    e.key.windowID=(Uint32)SDL_AtomicGet(&window_id);
    e.key.keysym.scancode=sc;e.key.keysym.sym=SDL_GetKeyFromScancode(sc);
    SDL_PushEvent(&e);
}
static void quit_game(void){SDL_Event e;SDL_zero(e);e.type=SDL_QUIT;SDL_PushEvent(&e);}
static void tap(SDL_Scancode sc,unsigned hold){push_key(sc,1);SDL_Delay(hold?hold:100);push_key(sc,0);SDL_Delay(200);}

static int script_thread(void *unused){
    (void)unused;
    unsigned origin=now_ms();
    for(unsigned i=0;i<step_count;i++){
        const step *s=&steps[i];
        unsigned begin=now_ms();
        fprintf(stderr,"[bench] t=%.3f step %u\n",(begin-origin)/1000.0,i+1);
        switch(s->kind){
        case S_SECTION:SDL_AtomicSet(&section_index,(int)s->ms);
            fprintf(stderr,"[bench] section %s\n",sections[s->ms]);break;
        case S_TAP:tap(s->key,s->ms);break;
        case S_DOWN:push_key(s->key,1);break;
        case S_UP:push_key(s->key,0);break;
        case S_SLEEP:SDL_Delay(s->ms);break;
        case S_QUIT:quit_game();return 0;
        case S_MENU:{
            /* Skip the start-up films with Escape and continue once the menu has
             * presented ordinary frames for two seconds with no film. */
            unsigned last_escape=0;
            for(;;){
                unsigned t=now_ms();
                if(t-begin>s->timeout)goto timeout;
                unsigned movie=(unsigned)SDL_AtomicGet(&last_movie_ms),menu=(unsigned)SDL_AtomicGet(&last_menu_ms);
                if(movie && t-movie<400 && t-last_escape>1200){tap(SDL_SCANCODE_ESCAPE,100);last_escape=now_ms();continue;}
                if(SDL_AtomicGet(&menu_frames)>=60 && menu && t-menu<300 && (!movie || t-movie>2000))break;
                SDL_Delay(20);
            }
            break;
        }
        case S_UNTIL_GAME:{
            unsigned last=0;
            for(;;){
                unsigned t=now_ms();
                if(t-begin>s->timeout)goto timeout;
                if(SDL_AtomicGet(&game_frames)>=10)break;
                if(!last || t-last>=s->every){tap(s->key,100);last=now_ms();}
                SDL_Delay(20);
            }
            break;
        }
        }
        continue;
timeout:
        fprintf(stderr,"[bench] step %u timed out after %u ms; closing the game\n",i+1,s->timeout);
        SDL_AtomicSet(&failed,1);quit_game();return 1;
    }
    return 0;
}

static void presented(const gp_render_present_sample *p){
    const int movie=gp_native_movie_active();
    gp_render_info info;const int have=gp_render_get_info(&info);
    unsigned t=now_ms();
    if(p->startup){SDL_AtomicSet(&menu_frames,0);SDL_AtomicSet(&game_frames,0);}
    else if(movie){SDL_AtomicSet(&last_movie_ms,(int)t);SDL_AtomicSet(&menu_frames,0);SDL_AtomicSet(&game_frames,0);}
    else if(p->phase==GP_RENDER_GAME){SDL_AtomicAdd(&game_frames,1);SDL_AtomicSet(&menu_frames,0);}
    else {SDL_AtomicSet(&last_menu_ms,(int)t);SDL_AtomicAdd(&menu_frames,1);SDL_AtomicSet(&game_frames,0);}
    if(!SDL_AtomicGet(&window_id)){
        SDL_Window *w=SDL_GL_GetCurrentWindow();
        if(w)SDL_AtomicSet(&window_id,(int)SDL_GetWindowID(w));
    }
    if(step_count && !SDL_AtomicGet(&started)){
        SDL_AtomicSet(&started,1);
        SDL_Thread *thread=SDL_CreateThread(script_thread,"gp-bench-input",NULL);
        if(thread)SDL_DetachThread(thread);else fprintf(stderr,"[bench] cannot start the input thread: %s\n",SDL_GetError());
    }
    if(!frames)return;
    if(!first_present){first_present=p->swap_end;previous_end=p->swap_end;}
    unsigned long long draws=have?info.draw_calls:0,triangles=have?info.triangles:0,packets=have?info.submitted_packets:0;
    fprintf(frames,"%llu,%s,%d,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%llu,%llu,%llu",(unsigned long long)frame_number++,
            p->phase==GP_RENDER_GAME?"game":"frontend",movie,sections[SDL_AtomicGet(&section_index)],
            ms(p->swap_end-first_present),ms(p->swap_end-previous_end),
            p->ready>previous_end?ms(p->ready-previous_end):0.0,ms(p->swap_begin-p->ready),ms(p->swap_end-p->swap_begin),
            draws-previous_draws,triangles-previous_triangles,packets-previous_packets);
    if(gp_render_parts_mode()){
        /* Frame parts (docs/FRAME-PARTS.md): the original engine's share is
         * the frame's work time less every measured part. */
        uint64_t part[GP_PART_COUNT],known=0;gp_render_parts_last(part);
        for(int i=0;i<GP_PART_COUNT;i++){fprintf(frames,",%.3f",ms(part[i]));known+=part[i];}
        uint64_t work=p->ready>previous_end?p->ready-previous_end:0;
        fprintf(frames,",%.3f,%.3f\n",work>known?ms(work-known):0.0,gp_render_parts_clock_ms());
    } else fputs(",,,,,,,,\n",frames);
    previous_end=p->swap_end;previous_draws=draws;previous_triangles=triangles;previous_packets=packets;
    if(!(frame_number%32))fflush(frames); /* keep most rows if the run is interrupted */
}

static int parse(const char *path){
    FILE *f=fopen(path,"r");
    if(!f){fprintf(stderr,"[bench] cannot read %s\n",path);return 0;}
    char line[256];unsigned number=0;
    while(fgets(line,sizeof line,f)){
        number++;char *hash=strchr(line,'#');if(hash)*hash=0;
        char word[32]={0},arg[NAME]={0};unsigned a=0,b=0;
        int n=sscanf(line,"%31s %39s %u %u",word,arg,&a,&b);
        if(n<1)continue;
        if(step_count==MAX_STEPS){fprintf(stderr,"[bench] %s: too many steps\n",path);fclose(f);return 0;}
        step *s=&steps[step_count];memset(s,0,sizeof *s);
        int ok=1;
        if(!strcmp(word,"menu")){s->kind=S_MENU;s->timeout=n>=2?(unsigned)atoi(arg):240000;}
        else if(!strcmp(word,"sleep")&&n>=2){s->kind=S_SLEEP;s->ms=(unsigned)atoi(arg);}
        else if(!strcmp(word,"quit"))s->kind=S_QUIT;
        else if(!strcmp(word,"section")&&n>=2){
            s->kind=S_SECTION;s->ms=section_count;snprintf(sections[section_count++],NAME,"%s",arg);
        }else if((!strcmp(word,"tap")||!strcmp(word,"down")||!strcmp(word,"up")||!strcmp(word,"until-game"))&&n>=2){
            s->key=SDL_GetScancodeFromName(arg);
            if(s->key==SDL_SCANCODE_UNKNOWN)ok=0;
            if(!strcmp(word,"tap")){s->kind=S_TAP;s->ms=n>=3?a:100;}
            else if(!strcmp(word,"down"))s->kind=S_DOWN;
            else if(!strcmp(word,"up"))s->kind=S_UP;
            else {s->kind=S_UNTIL_GAME;s->every=n>=3?a:1500;s->timeout=n>=4?b:180000;}
        }else ok=0;
        if(!ok){fprintf(stderr,"[bench] %s:%u: cannot read \"%s\"\n",path,number,word);fclose(f);return 0;}
        step_count++;
    }
    fclose(f);return 1;
}

void gp_bench_configure(void){
    const char *log=getenv("GP_FRAME_LOG"),*script=getenv("GP_BENCH_INPUT");
    snprintf(sections[0],NAME,"-");
    frequency=SDL_GetPerformanceFrequency();
    if(log&&*log){
        frames=fopen(log,"w");
        if(!frames)fprintf(stderr,"[bench] cannot write the frame log %s\n",log);
        else{
            setvbuf(frames,NULL,_IOFBF,1<<16);
            fprintf(frames,"frame,phase,movie,section,present_ms,interval_ms,work_ms,throttle_ms,swap_ms,draws,triangles,packets,"
                   "part_begin_ms,part_bridge_ms,part_draw_ms,part_shadows_ms,part_overlay_ms,part_gpu_ms,part_engine_ms,timing_clock_ms\n");
            atexit(close_log);
            fprintf(stderr,"[bench] frame log: %s\n",log);
        }
    }
    if(script&&*script){
        if(parse(script))fprintf(stderr,"[bench] input script: %s (%u steps)\n",script,step_count);
        else step_count=0;
    }
    if(frames||step_count)gp_render_present_hook(presented);
}
