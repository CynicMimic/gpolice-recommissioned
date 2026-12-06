/* Compiled after independently pinned OEM bodies by movie_close_original.py. */
enum { COMPLETE, SKIP, CLOSE, EARLY_CLOSE };
enum { VIDEO_OPEN=1, ARENA_ALLOC, DECODER_OPEN, TIMER_CLOSE, AUDIO_JOIN,
       AUDIO_CLOSE, DECODER_DONE, VIDEO_CLOSE, MOVIE_AUDIO_CLOSE, ARENA_FREE,
       ENGINE_CLOSE, WINDOW_CLOSE, REINITIALIZE, PROCESS_EXIT, CANCEL_REQUEST };
static unsigned mode, native, event_count, events[128], message_count, tokenize;
static int movie_live, arena_live, decoder_live, video_live, file_exists;
static uint32_t context=0x620000;
static void event(unsigned e){assert(event_count<128);events[event_count++]=e;}
static void done(void){esp+=4;}
static void forbidden(void){fprintf(stderr,"Unexpected decoder or error branch at %08x\n",g_cur_func);abort();}
void recomp_dump_trace(const char *why){fprintf(stderr,"Unexpected trace: %s\n",why);abort();}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}

/* Engine dependencies: effects are observed; the original wrappers, message
 * pump, cancellation flag and cleanup control flow execute without rewriting. */
void sub_00469E24(void){event(ENGINE_CLOSE);if(native)assert(!decoder_live&&!video_live&&!arena_live);done();}
void sub_00469CF0(void){done();}
void sub_00469BCC(void){event(WINDOW_CLOSE);done();}
void sub_0046A45C(void){done();}
void sub_004AC710(void){eax=0;done();}
void sub_004A9EDE(void){forbidden();}
void sub_00469940(void){done();}
void sub_00469BFC(void){event(REINITIALIZE);assert(!MEM32(0x532684));done();}
void sub_0046A108(void){done();}
void sub_0046A294(void){done();}
void sub_0046A2A0(void){done();}
void sub_0046A2AC(void){done();}
void sub_0046A35C(void){done();}
void sub_004D86CD(void){eax=tokenize++?0:0x610000;done();}
void sub_004BEA28(void){done();}
void sub_004A9F1D(void){eax=1;done();}
void sub_004AA0D7(void){assert(!arena_live);arena_live=1;event(ARENA_ALLOC);eax=0x600000;edx=1;done();}
void sub_004ABE5C(void){
    assert(!video_live);video_live=1;event(VIDEO_OPEN);
    if(mode==EARLY_CLOSE){
        assert(MEM32(0x53256c)==1);event(CANCEL_REQUEST);
        PUSH32(esp,RECOMP_RETADDR);sub_004699F4();
        assert(MEM32(0x52a818)==1&&MEM32(0x532684)==1&&events[event_count-1]==CANCEL_REQUEST);
    }
    eax=0;done();
}
void sub_004AC2AC(void){done();}
void sub_004AC528(void){assert(!decoder_live);assert(video_live);video_live=0;event(VIDEO_CLOSE);done();}
void sub_004AC5A4(void){assert(!decoder_live);event(MOVIE_AUDIO_CLOSE);done();}
void sub_004BE0EA(void){assert(arena_live&&!decoder_live&&!video_live);arena_live=0;event(ARENA_FREE);done();}
void sub_004DF828(void){MEM32(0x8020e0)=11;MEM32(0x80190c)=22;done();}
void sub_004DA894(void){done();}
void sub_004DAFC8(void){forbidden();}
void sub_004DB6E0(void){assert(mode==COMPLETE);done();}
void sub_004DC03C(void){assert(mode==COMPLETE);done();}
void sub_004D9EF8(void){forbidden();}
void sub_004E9A2C(void){forbidden();}
void sub_004DF75C(void){assert(mode==COMPLETE);MEM32(context+0x25f0)=0;done();}
void sub_004EAFC4(void){event(AUDIO_JOIN);done();}
void sub_004EADA8(void){event(AUDIO_CLOSE);MEM32(0x80190c)=0;done();}
void sub_004D8780(void){
    uint32_t saved[]={eax,ebx,ecx,edx,esi,edi,ebp};
    assert(arena_live&&video_live);movie_live=decoder_live=1;event(DECODER_OPEN);
    MEM32(context)=0x630000;MEM32(context+4)=0x630100;
    MEM32(context+8)=mode==COMPLETE?0xb7:0xb8;MEM32(context+12)=8;
    MEM32(context+0x25f0)=1;
    eax=context;PUSH32(esp,RECOMP_RETADDR);(native?sub_004D9BF8:original_004D9BF8)();
    assert(!MEM32(0x8020e0)&&!MEM32(0x80190c));
    if(mode!=COMPLETE)assert(MEM32(0x52a818)==1);
    decoder_live=movie_live=0;event(DECODER_DONE);
    eax=0;ebx=saved[1];ecx=saved[2];edx=saved[3];esi=saved[4];edi=saved[5];ebp=saved[6];done();
}
static void get_attributes(void){eax=file_exists?0:UINT32_MAX;esp+=8;}
static void peek(void){assert(movie_live);eax=(mode==SKIP||mode==CLOSE)&&!message_count;esp+=24;}
static void get_message(void){assert(!message_count);message_count++;eax=1;esp+=20;}
static void translate(void){eax=1;esp+=8;}
static void dispatch(void){
    assert(mode!=COMPLETE);uint32_t saved[]={eax,ebx,ecx,edx,esi,edi,ebp};
    event(CANCEL_REQUEST);PUSH32(esp,RECOMP_RETADDR);
    if(mode==SKIP)sub_004ABE50();else sub_004699F4();
    assert(MEM32(0x52a818)==1);
    assert(decoder_live&&video_live&&arena_live);
    assert(events[event_count-1]==CANCEL_REQUEST); /* no nested engine teardown */
    eax=0;ebx=saved[1];ecx=saved[2];edx=saved[3];esi=saved[4];edi=saved[5];ebp=saved[6];esp+=8;
}
static void kill_timer(void){assert(MEM32(esp+4)==11);event(TIMER_CLOSE);eax=0;esp+=8;}
static void process_exit(void){assert(MEM32(esp+4)==0);assert(!movie_live&&!arena_live&&!decoder_live&&!video_live);event(PROCESS_EXIT);eax=0;esp+=8;}
static void send_message(void){eax=0;esp+=20;}
recomp_func_t recomp_lookup(uint32_t va){
    switch(va){
    case 0x4f84a0:return get_attributes;case 0x4f83fc:return peek;
    case 0x4f83e0:return get_message;case 0x4f8428:return translate;
    case 0x4f83c8:return dispatch;case 0x4f83a4:return kill_timer;
    case 0x4f8460:return process_exit;case 0x4f8414:return send_message;
    default:fprintf(stderr,"Unexpected import %08x\n",va);abort();}
}
static void prepare(void *arena){
    memset(arena,0,0x900000);event_count=message_count=tokenize=0;
    movie_live=arena_live=decoder_live=video_live=0;file_exists=1;
    const uint32_t imports[]={0x4f84a0,0x4f83fc,0x4f83e0,0x4f8428,0x4f83c8,0x4f83a4,0x4f8460,0x4f8414};
    for(unsigned i=0;i<sizeof imports/sizeof *imports;i++)MEM32(imports[i])=imports[i];
    MEM32(0x5326b4)=1;MEM32(0x532534)=0x1234;
    strcpy((char*)(uintptr_t)(g_mem_base+0x532580),"movies/");
    strcpy((char*)(uintptr_t)(g_mem_base+0x610000),"inta.mpg");
    eax=0x610000;edx=640;ebx=480;ecx=1;esi=0x123456;edi=0x654321;ebp=0x112233;
    esp=0x700000;MEM32(esp)=RECOMP_RETADDR;MEM32(esp+4)=1;
}
static unsigned count(unsigned what){unsigned n=0;for(unsigned i=0;i<event_count;i++)n+=events[i]==what;return n;}
int main(void){
    void *arena=calloc(1,0x900000),*reference=malloc(0x700000);assert(arena&&reference);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    for(mode=COMPLETE;mode<=SKIP;mode++){
        unsigned expected_events[128],expected_count;uint32_t expected_regs[8];
        for(native=0;native<=1;native++){
            prepare(arena);(native?sub_0046AD94:original_0046AD94)();
            uint32_t actual[]={eax,ebx,ecx,edx,esi,edi,ebp,esp};
            assert(eax==1&&esp==0x700008&&esi==0x123456&&edi==0x654321&&ebp==0x112233);
            assert(count(REINITIALIZE)==1&&!count(ENGINE_CLOSE)&&!count(PROCESS_EXIT));
            if(!native){expected_count=event_count;memcpy(expected_events,events,sizeof events);memcpy(expected_regs,actual,sizeof actual);memcpy(reference,arena,0x700000);}
            else{assert(event_count==expected_count&&!memcmp(events,expected_events,event_count*sizeof *events));assert(!memcmp(actual,expected_regs,sizeof actual));assert(!memcmp(reference,arena,0x700000));}
        }
    }
    /* Missing file and disabled movies preserve original return/ABI and do not initialize anything. */
    for(unsigned missing=0;missing<2;missing++)for(native=0;native<=1;native++){
        prepare(arena);if(missing)file_exists=0;else MEM32(0x5326b4)=0;
        (native?sub_0046AD94:original_0046AD94)();assert(!event_count&&eax==!missing&&esp==0x700008);
    }
    native=1;mode=CLOSE;prepare(arena);sub_0046AD94();
    assert(eax==0&&esp==0x700008&&esi==0x123456&&edi==0x654321&&ebp==0x112233);
    assert(!count(REINITIALIZE)&&count(ENGINE_CLOSE)==1&&count(WINDOW_CLOSE)==1&&count(PROCESS_EXIT)==1);
    unsigned closed[]={VIDEO_OPEN,ARENA_ALLOC,DECODER_OPEN,CANCEL_REQUEST,TIMER_CLOSE,AUDIO_JOIN,AUDIO_CLOSE,DECODER_DONE,VIDEO_CLOSE,MOVIE_AUDIO_CLOSE,ARENA_FREE,ENGINE_CLOSE,WINDOW_CLOSE,PROCESS_EXIT};
    assert(event_count==sizeof closed/sizeof *closed&&!memcmp(events,closed,sizeof closed));
    assert(MEM32(0x532684)==1&&!MEM32(0x53256c)&&!MEM32(0x532578));
    mode=EARLY_CLOSE;prepare(arena);sub_0046AD94();
    assert(eax==0&&esp==0x700008&&!count(REINITIALIZE)&&count(ENGINE_CLOSE)==1&&count(PROCESS_EXIT)==1);
    assert(count(CANCEL_REQUEST)==1&&count(DECODER_DONE)==1&&count(ARENA_FREE)==1&&!message_count);
    /* A nonmovie close still executes precisely the original teardown. */
    unsigned original_events[128],original_count;
    for(native=0;native<=1;native++){
        prepare(arena);esp=0x700000;
        (native?sub_004699F4:original_004699F4)();assert(esp==0x700004);
        if(!native){original_count=event_count;memcpy(original_events,events,sizeof events);}
        else assert(event_count==original_count&&!memcmp(original_events,events,event_count*sizeof *events));
    }
    free(reference);free(arena);
    puts("PASS original complete/skip paths identical; original decoder cancellation/cleanup; deferred teardown; no post-exit reinitialization; missing/disabled/nonmovie ABI");
    return 0;
}
