"""Depth-tested textured editor camera. Geometry is resolved from the saved kit references."""
from collections import defaultdict
import ctypes as C
from ctypes.util import find_library
from functools import lru_cache
import math
import struct
import time
import numpy as np
import view_units as ui
from assets import model,first_frame
from media import CELL,resolve,u16,u32,decode_texture
from orbital import layout, sector_at, sky_kits, sky_scene
from terrain import cell_value,detail_key
from world_assets import COMPACT_GROUND,COMPACT_LOD,full_vertices
from space_assets import rotation
from preview_lighting import detail_chain, lit_batches, orbital_level, sequence
from world_assets import instance_lamps, placements, rotate
from terrain import preview_grid
from types import SimpleNamespace
from graphics import ANIMATION
from preview_graphics import Preview, view_rect, projection, flight_range

UNIT=16384.
VERT='''#version 150
in vec3 position;
in vec2 uv;
in vec3 tint;
uniform mat4 camera;
uniform vec4 pose;
uniform vec2 turn;
out vec2 texCoord;
out vec3 color;
out float depth;
out vec3 scenePosition;
void main() {
    vec3 p=vec3(turn.x*position.x+turn.y*position.z,position.y,
                -turn.y*position.x+turn.x*position.z)+pose.xyz;
    gl_Position=camera*vec4(p,1.0);
    texCoord=uv; color=tint; depth=gl_Position.w; scenePosition=p;
}
'''
FRAG='''#version 150
uniform sampler2D material;
uniform vec3 haze;
uniform bool background;
uniform vec2 fogRange;
uniform vec4 atmosphere;
uniform vec3 eye;
uniform bool radial;
in vec3 scenePosition;
float integral(float y){
    float t=max(0.0,y-atmosphere.w);
    return t<atmosphere.w?t*t/(2.0*atmosphere.w):t-.5*atmosphere.w;
}
uniform vec4 selectionColor;
in vec2 texCoord;
in vec3 color;
in float depth;
uniform sampler2D emissionMask;
out vec4 pixel;
out vec4 emission;
void main(){
    emission=vec4(0.0);
    vec4 tex=texture(material,texCoord);
    if(tex.a<0.45) discard;
    if(selectionColor.a>0.5){pixel=selectionColor;return;}
    if(background){pixel=vec4(tex.rgb*color,1.0);return;}
    float len=length(scenePosition-eye);
    float dist=radial?len:depth;
    float fade=clamp((dist-fogRange.x)/(fogRange.y-fogRange.x),0.0,1.0);
    vec3 lit=tex.rgb*color;
    float peak=max(tex.r,max(tex.g,tex.b));
    vec3 glow=lit*smoothstep(0.016,0.12,peak)*texture(emissionMask,texCoord).r*(1.0-fade);
    vec3 farColour=haze;
    if(atmosphere.w>0.0){
        float dy=scenePosition.y-eye.y;
        float mean=abs(dy)<0.0001?clamp((eye.y-atmosphere.w)/atmosphere.w,0.0,1.0):(integral(scenePosition.y)-integral(eye.y))/dy;
        float transmission=exp(-mean*len/16.0);
        glow*=transmission;
        lit=mix(atmosphere.rgb,lit,transmission);
        float distance=max(len,fogRange.y);
        float endY=eye.y+dy*distance/max(len,0.0001);
        float farMean=abs(dy)<0.0001?mean:(integral(endY)-integral(eye.y))/(endY-eye.y);
        farColour=atmosphere.rgb*(1.0-exp(-farMean*distance/16.0));
    }
    pixel=vec4(mix(lit,farColour,fade),1.0);
    emission=vec4(glow,1.0);
}
'''


class GL:
    def __init__(self, lookup=None):
        self.lib=None if lookup else C.CDLL(find_library("GL"));u=C.c_uint;i=C.c_int;v=C.c_void_p;f=C.c_float
        specs={"BindFragDataLocation":(None,u,u,C.c_char_p),"ActiveTexture":(None,u),
               "GetIntegerv":(None,u,v),"GetStringi":(C.c_char_p,u,u),"PixelStorei":(None,u,i),
               "Scissor":(None,i,i,i,i),"ClearBufferfv":(None,u,i,v),
               "CreateShader":(u,u),"ShaderSource":(None,u,i,C.POINTER(C.c_char_p),v),
               "CompileShader":(None,u),"GetShaderiv":(None,u,u,C.POINTER(i)),"GetShaderInfoLog":(None,u,i,v,v),
               "CreateProgram":(u,),"AttachShader":(None,u,u),"LinkProgram":(None,u),
               "GetProgramiv":(None,u,u,C.POINTER(i)),"GetProgramInfoLog":(None,u,i,v,v),"UseProgram":(None,u),
               "DeleteShader":(None,u),"DeleteProgram":(None,u),
               "GetAttribLocation":(i,u,C.c_char_p),"GetUniformLocation":(i,u,C.c_char_p),
               "Uniform1i":(None,i,i),"UniformMatrix4fv":(None,i,i,C.c_ubyte,v),"Uniform4f":(None,i,f,f,f,f),"Uniform3f":(None,i,f,f,f),
               "Uniform2f":(None,i,f,f),"GenBuffers":(None,i,C.POINTER(u)),"BindBuffer":(None,u,u),
               "BufferData":(None,u,C.c_ssize_t,v,u),"BindVertexArray":(None,u),"GenVertexArrays":(None,i,C.POINTER(u)),
               "VertexAttribPointer":(None,u,i,u,C.c_ubyte,i,v),"EnableVertexAttribArray":(None,u),
               "GenTextures":(None,i,C.POINTER(u)),"BindTexture":(None,u,u),"TexParameteri":(None,u,u,i),
               "TexImage2D":(None,u,i,i,i,i,i,u,u,v),"GenerateMipmap":(None,u),
               "Enable":(None,u),"Disable":(None,u),"ClearColor":(None,f,f,f,f),"Clear":(None,u),
               "Viewport":(None,i,i,i,i),"DrawArrays":(None,u,i,i),"LineWidth":(None,f),
               "IsEnabled":(C.c_ubyte,u),"ReadPixels":(None,i,i,i,i,u,u,v)}
        for n in ("Buffers","VertexArrays","Textures"):specs["Delete"+n]=(None,i,C.POINTER(u))
        for name,(ret,*args) in specs.items():
            if lookup:
                address = lookup(("gl"+name).encode())
                if not address:
                    raise RuntimeError(f"OpenGL function gl{name} unavailable")
                fn = C.CFUNCTYPE(ret, *args)(int(address))
            else:
                fn = getattr(self.lib,"gl"+name)
                fn.argtypes, fn.restype = args, ret
            setattr(self, name, fn)
    def name(self,kind):
        v=C.c_uint();getattr(self,"Gen"+kind)(1,C.byref(v));return v.value
    def program(self, fragment=FRAG):
        p=self.CreateProgram()
        for kind,source in ((0x8b31,VERT),(0x8b30,fragment)):
            s=self.CreateShader(kind);string=C.c_char_p(source.encode());self.ShaderSource(s,1,C.byref(string),None)
            self.CompileShader(s);ok=C.c_int();self.GetShaderiv(s,0x8b81,C.byref(ok))
            if not ok.value:
                log=C.create_string_buffer(1024);self.GetShaderInfoLog(s,1024,None,log);raise ValueError(log.value.decode())
            self.AttachShader(p,s);self.DeleteShader(s)
        self.BindFragDataLocation(p,0,b"pixel")
        self.BindFragDataLocation(p,1,b"emission")
        self.LinkProgram(p);ok=C.c_int();self.GetProgramiv(p,0x8b82,C.byref(ok))
        if not ok.value:raise ValueError("OpenGL could not link the GPed viewport shader")
        return p


@lru_cache(maxsize=1600)
def batches(k,rid):
    raw=k.get(rid);result=defaultdict(list)
    if k.game=="gp2":
        return {} if u16(raw,0)==COMPACT_LOD else lit_batches(k,rid)
    verts,scale,faces=model(k,rid)
    coords=np.asarray(verts,dtype=np.float32)*(scale/(256*UNIT))
    for ids,mat,uv,col in faces:
        idx=list(ids);v=coords[idx];normal=np.cross(v[1]-v[0],v[2]-v[0]);length=np.linalg.norm(normal)
        light=.68+.32*abs(float(np.dot(normal,[-.36,.82,-.44]))/length) if length else .85
        if mat is not None:rgb=[light]*3
        else:rgb=[min(1,x/63)*light for x in col]
        corners=[[*pt,*uv[2*i:2*i+2],*rgb] for i,pt in enumerate(v)]
        for n in ((0,1,2),(0,2,3))[:len(idx)-2]:result[mat].extend(corners[j] for j in n)
    return {mat:np.array(rows,dtype=np.float32) for mat,rows in result.items()}


@lru_cache(maxsize=24)
def sky_batches(k, layer):
    from space_assets import bake_space_mesh
    from world_assets import mesh_faces
    scene = sky_scene(k)
    if layer == "stars":
        vertices = np.zeros((len(scene.stars),8),dtype="f4")
        values = np.array(scene.stars)
        vertices[:,:3] = values[:,:3]/UNIT
        vertices[:,5:] = values[:,3:]/255
        return {None:vertices}
    pieces = [item for item in scene.background if item.mode == layer]
    models = {}
    for item in pieces:
        rid = item.model
        data = k.get(rid)
        offsets = k.reloc(rid)
        textures = {u32(data,off):k.texture(u32(data,off)) for off in offsets}
        models[rid], _ = mesh_faces(data,set(offsets),(),textures)
    output = {}
    for material, packed in bake_space_mesh(pieces,models).items():
        vertices = np.array(packed,dtype="f4").reshape(-1,8)
        vertices[:,:3] /= UNIT
        output[None if material == -1 else material] = vertices
    return output


def block_centre(region, index):
    return (region.x + (index % region.columns) * CELL + CELL // 2,
            region.z + (region.rows - 1 - index // region.columns) * CELL + CELL // 2)


@lru_cache(maxsize=140)
def block_contents(kit, tile, detail):
    """The model placements and lighting records used by all city views."""
    cell = SimpleNamespace(x=0, z=0, columns=1, rows=1, cells=bytes((tile, 0)))
    lamps, levels = [], {}
    stamps = tuple(placements(preview_grid(kit, tile, detail), region=cell,
                              lamps=lamps, placement_levels=levels))
    return stamps, tuple(row[2] for row in lamps), levels


@lru_cache(maxsize=140)
def block_mesh(k,variant):
    tile,detail,turn,extra=variant
    stamps, lamps, levels = block_contents(k, tile, detail)
    sources = lamps + extra
    out = defaultdict(list)
    for rid,(x,y,z,yaw) in stamps:
        try:
            if k.game=="gp2" and u16(k.get(rid),0)!=COMPACT_LOD:
                data=k.get(rid)
                slots=instance_lamps(sources,int(x),int(y),int(z),u16(data,0)==COMPACT_GROUND,
                                    levels.get((rid,(x,y,z,yaw)),(0,))[0]==0x30 and u16(data,2)>=2000)
                # The light calculation uses the tile frame for local lamp vectors.
                local_matrix=rotation(yaw,0,0)
                src=lit_batches(k,rid,local_matrix,slots)
            else:
                src=batches(k,rid)
                if k.game=="gp1" and sources:
                    slots=instance_lamps(sources,int(x),int(y),int(z),False,False)
                    if any(row[0] for row in slots):
                        rot=np.array(rotation(yaw,0,0)).reshape(3,3)/16384
                        lit={}
                        for mat,buf in src.items():
                            tris=buf[:,:3].reshape(-1,3,3)
                            normals=np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0])@rot
                            normals/=np.maximum(1e-9,np.linalg.norm(normals,axis=1,keepdims=True))
                            tint=np.zeros((len(tris),3))
                            for strength,_,colour,*normal in slots:
                                beam=np.maximum(0,-(normals@normal)/16384)
                                rgb=np.array([(colour>>10)&31,(colour>>5)&31,colour&31])/31
                                tint+=beam[:,None]*rgb*strength/255
                            lit[mat]=buf.copy()
                            lit[mat][:,5:8]*=1+np.repeat(tint,3,axis=0)
                        src=lit
        except (ValueError,KeyError,IndexError,struct.error):continue
        a=yaw*math.tau/65536;c=math.cos(a);s=math.sin(a)
        for mat,buf in src.items():
            v=buf.copy();v[:,0]=buf[:,0]*c+buf[:,2]*s+x/UNIT-4;v[:,2]=buf[:,2]*c-buf[:,0]*s+z/UNIT-4
            v[:,1]+=y/UNIT;out[mat].append(v)
    return {mat:np.concatenate(parts) for mat,parts in out.items()}


class PerspectiveView:
    fragment = FRAG

    def init_camera(self, host):
        self.host=host
        self.keys=set();self.drag=None;self.gl=None;self.failure=None;self.preview=None
        self.eye=np.zeros(3);self.yaw=0.;self.pitch=-.12;self.gpu={};self.tex={};self.vertexarrays=[];self.buffers=[]
        self.started=self.last=time.monotonic();self.next_material_change=None

    def frame(self,key=None):
        h=self.host;o=h.scene.get(key) or h.scene.get("player")
        if not o:return
        self.yaw=o["yaw"]*math.tau/65536+.43;self.pitch=-.72
        pos=np.array([o[a] for a in "xyz"])/UNIT
        self.eye=pos+[-math.sin(self.yaw)*7.8,7.8,-math.cos(self.yaw)*7.8]
        self.queue_render()
    def setup(self,*_):
        self.make_current()
        if self.get_error():
            self.failure = str(self.get_error())
            self.host.notice(self.failure)
            return
        try:
            self.failure=None
            g=self.gl=GL(getattr(self,"lookup",None));self.preview=Preview(g);self.program=g.program(self.fragment);self.shader={k:g.GetAttribLocation(self.program,k.encode()) for k in ("position","uv","tint")}
            self.shader.update({k:g.GetUniformLocation(self.program,k.encode()) for k in ("camera","turn","pose","haze","background","fogRange","atmosphere","eye","radial","selectionColor")})
            g.UseProgram(self.program)
            g.Uniform1i(g.GetUniformLocation(self.program,b"emissionMask"),1)
            g.UseProgram(0)
        except Exception as e:self.failure=str(e);self.host.notice("Perspective: "+str(e))
    def apply_graphics(self):
        if self.preview:self.preview.options=None
        self.queue_render()
    def texture_names(self):
        return [name for pair in self.tex.values() for name in pair]
    def release_meshes(self):
        # Drop the Python handles even if the context was already lost.
        if not self.get_error():
            for kind, ids in (("Buffers", self.buffers), ("Textures", self.texture_names()),
                              ("VertexArrays", self.vertexarrays)):
                if ids:
                    getattr(self.gl, "Delete"+kind)(len(ids), (C.c_uint*len(ids))(*ids))
        self.gpu.clear()
        self.tex.clear()
        self.buffers.clear()
        self.vertexarrays.clear()

    def cleanup(self,*_):
        if not self.gl:return
        self.make_current()
        if not self.get_error():
            if self.preview:self.preview.close()
            if hasattr(self,"program"):self.gl.DeleteProgram(self.program)
        self.release_meshes()
        self.gl = None
    def texture(self,k,mat):
        # Mapping the destination material here keeps editor and package in sync.
        # A damaged ATX table falls back to its stored slot for this frame.
        try:timeline=sequence(k,mat)
        except (ValueError,KeyError,struct.error):timeline=None
        if timeline:
            period,frames=timeline
            slot = self.material_clock // period
            step = ANIMATION[self.host.graphics["Graphics.AnimatedTextures"]] if self.host.p["version"]==2 else 1
            index = slot % len(frames)
            mat = frames[index-index%step if step else 0]
            if step and len(frames) > step:
                change = (slot + min(step-index%step,len(frames)-index)) * period
                if self.next_material_change is None or change < self.next_material_change:
                    self.next_material_change = change
        if k==self.host.k and str(mat) in self.host.p["textures"]:k,mat=resolve(self.host.p["textures"][str(mat)],"TEX")
        key=(k,mat)
        if key not in self.tex:
            if mat is None:
                w,h,rgba,indices=1,1,b"\xff"*4,None
            elif self.preview.gamma:
                w,h,rgba,indices=decode_texture(k,mat,k.group,with_indices=True)
            else:
                w,h,rgba=k.texture(mat);indices=None
            self.tex[key]=self.preview.upload(mat,w,h,rgba,indices)
        return self.tex[key]
    def upload(self,k,typ,rid):
        key=k,typ,rid
        if key not in self.gpu:
            g=self.gl;parts=[]
            try:
                src=lit_batches(k,*rid) if typ=="orbital" else {"block":block_mesh,"sky":sky_batches,"shape":batches}[typ](k,rid)
            except (KeyError,ValueError,struct.error,IndexError):src={}
            for mat,data in src.items():
                vao=g.name("VertexArrays");vbo=g.name("Buffers");self.vertexarrays.append(vao);self.buffers.append(vbo)
                g.BindVertexArray(vao);g.BindBuffer(0x8892,vbo);g.BufferData(0x8892,data.nbytes,data.ctypes.data,0x88e4)
                for name,n,offset in (("position",3,0),("uv",2,12),("tint",3,20)):
                    i=self.shader[name];g.EnableVertexAttribArray(i);g.VertexAttribPointer(i,n,0x1406,0,32,offset)
                parts.append((mat,vao,len(data)))
            self.gpu[key]=parts
        return self.gpu[key]
    def draw_mesh(self,k,typ,id,pos,angle):
        g=self.gl;g.Uniform4f(self.shader["pose"],*pos,0);g.Uniform2f(self.shader["turn"],math.cos(angle),math.sin(angle))
        for mat,vao,n in self.upload(k,typ,id):
            material,mask=self.texture(k,mat)
            g.ActiveTexture(0x84c1);g.BindTexture(3553,mask)
            g.ActiveTexture(0x84c0);g.BindTexture(3553,material);g.BindVertexArray(vao);g.DrawArrays(0 if typ=="sky" and id=="stars" else 4,0,n)
    def camera_matrix(self,matrix):
        data=np.ascontiguousarray(matrix.T,dtype="f4")
        self.gl.UniformMatrix4fv(self.shader["camera"],1,0,data.ctypes.data)
    def draw_compound(self,k,o):
        raw=k.get(o["resource"])
        transform=np.eye(4);transform[:3,:3]=np.array(rotation(o["yaw"],o["pitch"],o["roll"])).reshape(3,3).T/16384.
        transform[:3,3]=[o[a]/UNIT for a in "xyz"]
        self.camera_matrix(self.matrix@transform)
        level=None
        for i in range(u32(raw,4)):
            primary,alternate,x,y,z,flags=struct.unpack_from("<II3iI",raw,8+i*24)
            rid=alternate if flags&1 else primary
            if not rid:continue
            try:chain=detail_chain(k,rid)
            except (ValueError,KeyError,struct.error):continue
            if i==0 or level is None:
                anchor=transform@np.array([x/UNIT,y/UNIT,z/UNIT,1])
                level=0 if self.host.graphics["Graphics.FullDetail"]=="true" else orbital_level(chain,(anchor[:3]-self.eye)*UNIT)
            if level<len(chain):
                pose=rotation(o["yaw"],o["pitch"],o["roll"])
                self.draw_mesh(k,"orbital",(chain[level][0],pose),(x/UNIT,y/UNIT,z/UNIT),0)
        self.camera_matrix(self.matrix)
    def draw_sky(self,k,proj,view):
        """Draw the background and stars of the sector containing the camera."""
        h=self.host;g=self.gl
        try:
            point = dict(zip("xyz",self.eye*UNIT))
            index = sector_at(k,point,h.p)
            row = layout(k,h.p)[index] if index is not None else None
            donor = sky_kits()[row["background"]] if row else k
            stars = sky_kits()[row["stars"]] if row else k
        except (ValueError,KeyError,OSError,struct.error):return
        centred = view.copy()
        centred[:3,3] = 0
        self.camera_matrix(proj @ centred)
        g.Disable(0xb71)
        g.Uniform1i(self.shader["background"],1)
        try:
            self.draw_mesh(stars,"sky","stars",(0,0,0),0)
            for layer in (1,0):
                self.draw_mesh(donor,"sky",layer,(0,0,0),0)
        finally:
            g.Uniform1i(self.shader["background"],0)
            g.Enable(0xb71)
            self.camera_matrix(self.matrix)
    def forward(self):
        c=math.cos(self.pitch)
        return np.array([math.sin(self.yaw)*c,math.sin(self.pitch),math.cos(self.yaw)*c])
    def render(self,w,context):
        if not self.gl or self.failure:return True
        try:self.paint()
        except Exception as exc:
            self.failure=str(exc);self.host.notice(f"Perspective error: {exc}")
            import traceback;traceback.print_exc()
        return True
    def clock_at(self, now):
        elapsed = now - self.started
        return 11100 + int(elapsed * 50) * 1040 // 50 if self.host.k.game == "gp2" else int(elapsed * 1000)

    def paint(self,ids=None):
        h=self.host;g=self.gl;values=h.graphics
        combined=h.p["version"]==2
        if self.preview.options!=(values,combined):
            ids_to_drop=self.texture_names()
            if ids_to_drop:g.DeleteTextures(len(ids_to_drop),(C.c_uint*len(ids_to_drop))(*ids_to_drop))
            self.tex.clear()
            self.preview.configure(values,combined)
        scale=self.get_scale_factor()
        width=max(1,self.get_allocated_width());height=max(1,self.get_allocated_height())
        self.view_bounds=view_rect(values,width,height)
        rect=tuple(round(n*scale) for n in self.view_bounds)
        dest=self.preview.begin(round(width*scale),round(height*scale)) if ids is None else -1
        try:self.scene_pass(ids,rect)
        finally:self.preview.finish(dest,rect)

    def scene_pass(self,ids,rect):
        h=self.host;g=self.gl;k=h.k;values=h.graphics
        self.material_clock = self.clock_at(time.monotonic())
        self.next_material_change = None
        x0,y0,width,height=self.view_bounds
        g.Viewport(*rect)
        sky=h.p["skies"].get(str(h.region_id),h.region().sky if h.region() else [10,16,25])
        mode=values["Graphics.Haze"]
        haze=[.035+.80*v/255 for v in sky] if h.region() and mode!="off" else [0,0,0]
        flight=h.flight_fog.get_active() and bool(h.region())
        sky_colour=haze if ids is None and not flight else (0,0,0)
        g.Disable(0xc11);g.ClearColor(0,0,0,1);g.Clear(0x4100)
        g.Enable(0xc11);g.Scissor(*rect)
        g.ClearBufferfv(0x1800,0,(C.c_float*4)(*sky_colour,1))
        g.Disable(0xc11);g.Enable(0xb71);g.Disable(0xb44);g.UseProgram(self.program)
        g.Uniform4f(self.shader["selectionColor"],0,0,0,float(ids is not None))
        pc=k.game=="gp1"
        fade,black,radial=flight_range(values,pc,h.p["version"]==2)
        fog=(fade/UNIT,black/UNIT) if flight else (20,48) if h.region() else (20000000/UNIT,20000001/UNIT)
        ceiling=max(1,h.region().ceiling)*.4/UNIT if h.region() and mode=="atmospheric" else 0
        strength=213 if pc else values["Graphics.HazeStrength"]
        g.Uniform4f(self.shader["atmosphere"],*[min(1,v*strength/25500) for v in sky],ceiling)
        g.Uniform3f(self.shader["eye"],*self.eye)
        g.Uniform1i(self.shader["radial"],int(flight and radial))
        g.Uniform2f(self.shader["fogRange"],*fog)
        g.Uniform3f(self.shader["haze"],*((0,0,0) if flight else haze))
        f=self.forward();right=np.array([math.cos(self.yaw),0,-math.sin(self.yaw)]);up=np.cross(f,right)
        view=np.eye(4);view[:3,:3]=[right,up,-f];view[:3,3]=-view[:3,:3]@self.eye
        cot=projection(values,bool(h.region()),pc)
        near=.025;far=(black/UNIT*131072/110000 if flight else 56) if h.region() else 20000000/UNIT
        proj=np.array([[cot*height/width,0,0,0],[0,cot,0,0],[0,0,-(far+near)/(far-near),-2*near*far/(far-near)],[0,0,-1,0]])
        self.matrix=proj@view;gpu=np.ascontiguousarray(self.matrix.T,dtype='f4')
        g.UniformMatrix4fv(self.shader["camera"],1,0,gpu.ctypes.data)
        r=h.region()
        if not r and ids is None:
            self.draw_sky(k,proj,view)
        if r and h.visible["Terrain"]:
            for j in range(r.columns*r.rows):
                cx, cz = block_centre(r, j)
                pos=np.array([cx/UNIT,0,cz/UNIT])
                delta=pos-self.eye
                if np.dot(delta,delta)>max(46,far+6 if flight else 46)**2 or np.dot(delta,f)<-7:continue
                tile,turn,level=cell_value(k,h.p,h.region_id,j,h.regions);pos[1]=level/8
                extras=[]
                for lamp in h.p.get("lamps",{}).values():
                    dx,dz=rotate(lamp["x"]-pos[0]*UNIT,lamp["z"]-pos[2]*UNIT,-turn*16384)
                    if max(abs(dx),abs(dz))<=CELL/2+2*lamp["radius"]:
                        extras.append((int(dx+CELL/2),int(lamp["y"]-pos[1]*UNIT),int(dz+CELL/2),lamp["colour"],lamp["radius"]))
                self.draw_mesh(k,"block",(tile,detail_key(h.p,h.region_id,j),turn,tuple(extras)),pos,turn*math.pi/2)
        self.pick=[]
        for key,o in h.scene.items():
            if not h.shown(o):continue
            pos=np.array([o[a] for a in "xyz"])/UNIT
            distance=np.linalg.norm(pos-self.eye)
            if distance>(48 if r and not flight else far) or (o.get("kind")=="player" and distance<.025):continue
            if ids is not None:
                ids.append(key)
                number=0 if h.locked[h.layer(o)] else len(ids)
                g.Uniform4f(self.shader["selectionColor"],(number&255)/255,((number>>8)&255)/255,((number>>16)&255)/255,1)
            if o.get("kind")=="compound":
                self.draw_compound(k,o);lib=None
            elif "asset" in o:lib,rid=resolve(o["asset"],"SHP")
            elif o.get("kind") in ("actor","player"):
                lib=k;index=o["template"]
                try:
                    if o["kind"]=="player" and h.p["version"]==2:
                        from custom_maps import VEHICLES
                        from media import kit as vehicle_kit
                        lib=vehicle_kit("gp2", VEHICLES[h.p["vehicle"]])
                        index=lib.player
                    elif "donor_actor" in o:
                        from actors import donor_actor
                        lib,index=donor_actor(o["donor_actor"])
                    rid=u32(lib.script,lib.records[index]+12)
                    if rid not in lib.binding or lib.kind(rid)!="SHP":lib=None
                except (ValueError,KeyError,IndexError,OSError,struct.error):lib=None
            else:lib=None
            if lib:self.draw_mesh(lib,"shape",rid,pos,o["yaw"]*math.tau/65536)
            cp=self.matrix@[*pos,1.]
            if cp[3]>0:
                screen=((cp[0]/cp[3]+1)*width/2,(1-cp[1]/cp[3])*height/2)
                if 0<=screen[0]<width and 0<=screen[1]<height:
                    self.pick.append((x0+screen[0],self.get_allocated_height()-y0-height+screen[1],key,cp[3]))
        g.BindVertexArray(0)
        if hasattr(h,"overlay"):h.overlay.queue_draw()
    def geometry_at(self,x,y):
        if not self.gl or self.failure:return None
        self.make_current()
        if self.get_error():return None
        self.attach_buffers()
        g=self.gl;ids=[];pixel=(C.c_ubyte*4)()
        # Read the visible textured surface, including alpha holes and terrain occlusion.
        caps=(0x8db9,0xbd0,0xbe2)  # FRAMEBUFFER_SRGB, DITHER, BLEND
        enabled=[cap for cap in caps if g.IsEnabled(cap)]
        for cap in enabled:g.Disable(cap)
        try:
            self.paint(ids)
            scale=self.get_scale_factor()
            g.ReadPixels(int(x*scale),round(self.get_allocated_height()*scale)-1-int(y*scale),
                         1,1,0x1908,0x1401,C.addressof(pixel))
        finally:
            for cap in enabled:g.Enable(cap)
            self.queue_render()
        number=pixel[0]+(pixel[1]<<8)+(pixel[2]<<16)
        return ids[number-1] if 0<number<=len(ids) else None
    def unfocus(self,*_):self.keys.clear();self.drag=None;return False
    def ray_plane(self,x,y,altitude):
        if not hasattr(self,"matrix"):return None
        inverse=np.linalg.inv(self.matrix)
        x0,y0,width,height=self.view_bounds
        x-=x0;y-=self.get_allocated_height()-y0-height
        if not (0<=x<width and 0<=y<height):return None
        ray=inverse@np.array([2*x/width-1,1-2*y/height,1,1])
        direction=ray[:3]/ray[3]-self.eye
        if abs(direction[1])<1e-7:return None
        t=(altitude/UNIT-self.eye[1])/direction[1]
        if not 0<t<=1:return None
        hit=(self.eye+t*direction)*UNIT
        return round(hit[0]),round(hit[2])
    def press(self,w,e):
        self.grab_focus();self.drag=(e.x,e.y,self.yaw,self.pitch)
        self.movement=None
        h=self.host;o=h.scene.get(h.selected)
        if e.button==1 and h.tool=="Select" and o and not h.locked[h.layer(o)]:
            if e.state&ui.CONTROL:self.movement=("plane",o,self.ray_plane(e.x,e.y,o["y"]))
            elif e.state&ui.ALT:self.movement=("height",o,None)
        return True
    def motion(self,w,e):
        if self.drag and not self.movement:
            x,y,yaw,pitch=self.drag;self.yaw=yaw+(e.x-x)*.006;self.pitch=max(-1.45,min(1.45,pitch-(e.y-y)*.006));self.queue_render()
        return True
    def release(self,w,e):
        if self.drag and self.movement:
            mode,o,origin=self.movement;h=self.host
            if mode=="height":
                alt=o["y"]+round((self.drag[1]-e.y)*max(32,np.linalg.norm(self.eye-np.array([o[a] for a in "xyz"])/UNIT)*48))
                if h.snap:alt=round(alt/h.snap)*h.snap
                h.translate(0,alt-o["y"],0)
            elif origin:
                end=self.ray_plane(e.x,e.y,o["y"])
                if end:h.move_selected(*h.snapped(o["x"]+end[0]-origin[0],o["z"]+end[1]-origin[1]))
            self.drag=None;self.movement=None;return True
        if self.drag and e.button==1 and math.hypot(e.x-self.drag[0],e.y-self.drag[1])<4:
            if self.host.tool!="Select":
                hit=self.ray_plane(e.x,e.y,getattr(self.host,"place_y",0) if self.host.tool!="Paint" else 0)
                if hit:self.host.place(*hit)
                else:self.host.notice("Aim the camera toward the placement altitude.")
                self.drag=None;return True
            hits=[(math.hypot(e.x-x,e.y-y),d,key) for x,y,key,d in getattr(self,"pick",())
                  if key in self.host.scene and not self.host.locked[self.host.layer(self.host.scene[key])]
                  and math.hypot(e.x-x,e.y-y)<ui.size(14)]
            closest=min(hits) if hits else None
            key=closest[2] if closest and closest[0]<=ui.size(6) else self.geometry_at(e.x,e.y)
            if key is None and closest:key=closest[2]
            self.host.pick_object(key,bool(e.state&ui.SHIFT))
        self.drag=None;return True
    def tick(self):
        now=time.monotonic();dt=min(.08,now-self.last);self.last=now
        if self.get_mapped() and self.next_material_change is not None and self.clock_at(now) >= self.next_material_change:
            self.queue_render()
        if self.get_mapped() and self.keys:
            k=self.keys;speed=dt*(13 if "shift_l" in k or "shift_r" in k else 4)
            self.eye+=self.forward()*(("w" in k or "up" in k)-("s" in k or "down" in k))*speed
            self.eye+=np.array([math.cos(self.yaw),0,-math.sin(self.yaw)])*(("d" in k or "right" in k)-("a" in k or "left" in k))*speed
            self.eye[1]+=(("e" in k)-("q" in k))*speed;self.queue_render()
        return True
    def zoom_by(self,e,delta):
        step=-delta
        if step:self.eye+=self.forward()*step;self.queue_render()
        return True
