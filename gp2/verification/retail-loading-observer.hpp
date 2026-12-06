// Included only by the loading investigation's offscreen verification runner.
// Read the same serialized image as the runner's 'ram' command. No guest writes.
struct LoadingObserver {
    std::ofstream csv;
    std::vector<uint8_t> state,logo,caption;
    size_t ram=0,sector=0,drive=0;
    unsigned brief=0,model=0,script=0;
    bool on() const {return csv.is_open();}
    void stop(){csv.close();}
    static uint32_t word(const uint8_t* p){uint32_t value;std::memcpy(&value,p,4);return value;}
    size_t section(const std::string& tag,uint32_t length) const {
        std::vector<uint8_t> marker{uint8_t(tag.size())};
        marker.insert(marker.end(),tag.begin(),tag.end());
        for(unsigned shift=0;shift<32;shift+=8)marker.push_back(uint8_t(length>>shift));
        auto at=std::search(state.begin(),state.end(),marker.begin(),marker.end());
        if(at==state.end()||size_t(state.end()-at)<marker.size()+length)throw std::runtime_error("Missing state field: "+tag);
        return static_cast<size_t>(at-state.begin())+marker.size();
    }
    static std::vector<uint8_t> image(const char* filename,size_t size) {
        std::ifstream file(filename,std::ios::binary);
        std::vector<uint8_t> data{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
        if(data.size()!=size)throw std::runtime_error("Invalid retail template");
        return data;
    }
    bool match(const std::vector<uint8_t>& tpl,unsigned x,unsigned y,unsigned w,unsigned h) const {
        if(width!=320||height!=252)return false;
        for(unsigned i=0;i<h;i++)
            if(std::memcmp(pixels.data()+3*((y+i)*width+x),tpl.data()+3*i*w,3*w))return false;
        return true;
    }
    void start(std::istringstream& args) {
        std::string name;
        if(!(args>>name>>brief>>model>>script)||name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")!=std::string::npos||
            std::max({brief,model,script})>=16384)throw std::runtime_error("Invalid loading observation");
        if(on())stop();
        if(state.empty()){
            state=serialize();ram=section("MainRAM.data8",0x200000);
            sector=section("CurSector",4);drive=section("DriveStatus",4);
            logo=image("logo.rgb",96*48*3);caption=image("loading.rgb",104*17*3);
        }
        csv.open(name+".csv");csv.exceptions(std::ios::failbit|std::ios::badbit);
        csv<<"field,pad,width,height,logo,loading,visible,sector,drive,brief,preview,script,portraits,clock,actor,active,live_script,pose,view,shell,target,bytes,voicebank,voicechannel,entryphase,entryblock,distance,camera_height,camera_tilt,forward_x,forward_z\n";
    }
    void sample() {
        if(!retro_serialize(state.data(),state.size()))throw std::runtime_error("Retail state sampling failed");
        auto mem=[&](uint32_t offset){return word(state.data()+ram+offset);};
        auto in_ram=[](uint32_t address){return address>=0x80000000&&address<=0x801ffe00&&!(address&3);};
        auto slot=[&](unsigned id){return mem(0x40874+4*id);};
        unsigned portraits=0;
        for(unsigned i=0;i<5;i++)if(in_ram(slot(12+i)))portraits|=1u<<i;
        const uint32_t actor=mem(0xb5ab0),live=mem(0xb5718);
        uint32_t pose=0;
        int16_t forward_x=0,forward_z=0;
        if(in_ram(actor)&&in_ram(live)&&live==slot(script)){
            const uint32_t body=mem((actor&0x1fffff)+44);
            if(in_ram(body)){
                auto bytes=state.data()+ram+(body&0x1fffff);
                // Just the player's nine signed attitude components and three world coordinates.
                std::memcpy(&forward_x,bytes+0x30,2);
                std::memcpy(&forward_z,bytes+0x34,2);
                pose=2166136261u;
                for(unsigned i=0;i<18;i++)pose=(pose^bytes[0x24+i])*16777619u;
                for(unsigned i=0;i<12;i++)pose=(pose^bytes[0x4c+i])*16777619u;
            }
        }
        const bool visible=std::any_of(pixels.begin(),pixels.end(),[](uint8_t v){return v!=0;});
        csv<<field<<','<<pad<<','<<width<<','<<height<<','<<match(logo,115,83,96,48)<<','<<(match(caption,30,11,104,17)||match(caption,27,11,104,17))
           <<','<<visible<<','<<int32_t(word(state.data()+sector))<<','<<int32_t(word(state.data()+drive))
           <<','<<slot(brief)<<','<<slot(model)<<','<<slot(script)<<','<<portraits<<','<<mem(0x40100)
           <<','<<actor<<','<<mem(0xb5ab4)<<','<<live<<','<<pose<<','<<mem(0x4009c)<<','<<mem(0x400a4)
           <<','<<mem(0x400c4)<<','<<mem(0x400c8)<<','<<int32_t(mem(0x4edc8))<<','<<int32_t(mem(0x4eddc))<<','<<mem(0x51600)<<','<<mem(0xb4c08)<<','<<int32_t(mem(0xb4e38))<<','<<int32_t(mem(0xb4e58))<<','<<int16_t(mem(0xb4e48))<<','<<forward_x<<','<<forward_z<<'\n';
    }
} loading_observer;
