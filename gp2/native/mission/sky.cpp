#include "sky.hpp"
#include "steering.hpp"

#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>

namespace woj::mission {

namespace {
Vec3 view_coordinates(Vec3 point, double yaw, double pitch, double roll) {
    const double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const double cr = std::cos(roll), sr = std::sin(roll);
    const double side = cy*point.x - sy*point.z, along = sy*point.x + cy*point.z;
    const double up = cp*point.y - sp*along;
    return {cr*side - sr*up, sr*side + cr*up, sp*point.y + cp*along};
}

int approximate_distance(int a, int b) {
    return std::max(a,b) + (std::min(a,b) >> 1);
}
} // namespace

double orbital_draw_limit(const std::vector<SpaceScenery>& regions,Vec3 eye,bool unlocked) {
    double far=orbital_far;
    if(unlocked)for(const auto& region:regions) {
        const auto c=region.center;
        far=std::max(far,std::hypot(c.x-eye.x,c.y-eye.y,c.z-eye.z)+region.radius+1);
    }
    return far;
}
bool space_region_visible(const SpaceScenery& region, Vec3 eye, double yaw, double pitch, double roll, double extend, double fov,double far) {
    Vec3 offset{region.center.x-eye.x, region.center.y-eye.y, region.center.z-eye.z};
    const auto p = view_coordinates(offset, yaw, pitch, roll);
    if (!(p.z >= 5-region.radius && p.z <= far+region.radius)) return false;
    if (fov <= 1) {
        if ((-4733*p.z + 15718*std::abs(p.y))/16384 >= region.radius) return false;
    } else {
        // A wider FOV: the same unit top/bottom plane with its slope widened.
        const double slope = fov*4733/15718., cosine = 1/std::sqrt(1+slope*slope);
        if (std::abs(p.y)*cosine - p.z*slope*cosine >= region.radius) return false;
    }
    extend *= fov < 1 ? 1 : fov;
    if (extend <= 1) return (-8473*p.z + 14067*std::abs(p.x))/16384 < region.radius;
    // Hor+: the same unit side-plane test with its slope widened by `extend`.
    const double slope = extend*8473/14067., cosine = 1/std::sqrt(1+slope*slope);
    return std::abs(p.x)*cosine - p.z*slope*cosine < region.radius;
}

unsigned space_detail(const std::vector<SpacePart>& compound, Vec3 eye) {
    const auto& first = compound.front();
    const int x = int(std::abs(eye.x-first.position.x)), y = int(std::abs(eye.y-first.position.y));
    const int z = int(std::abs(eye.z-first.position.z));
    const auto distance = approximate_distance(approximate_distance(x, y), z);
    unsigned lod = 0;
    while (lod < first.lods.size() && first.lods[lod].threshold < distance) ++lod;
    return lod;
}

void apply_space_transform(const SpacePart& part) {
    const auto& m = part.matrix;
    const double model[] = {
        m[0]/16384., m[1]/16384., m[2]/16384., 0.,
        m[3]/16384., m[4]/16384., m[5]/16384., 0.,
        m[6]/16384., m[7]/16384., m[8]/16384., 0.,
        part.position.x, part.position.y, part.position.z, 1.
    };
    glMultMatrixd(model);
}

int SpaceDust::next_random() {
    random_ = random_*12345u+1;
    return int(random_ & 0x7fff);
}

void SpaceDust::advance(const SteeringTables& tables, Vec3 eye, double yaw, double pitch, double roll) {
    const Vec3 ex=view_coordinates({1,0,0},yaw,pitch,roll);
    const Vec3 ey=view_coordinates({0,1,0},yaw,pitch,roll);
    const Vec3 ez=view_coordinates({0,0,1},yaw,pitch,roll);
    count_=0;
    for (std::size_t i=0; count_<pixels_.size(); i=(i+1)%particles_.size()) {
        auto& particle=particles_[i];
        if (!particle.active) {
            int x=(next_random()-16383)>>1, y=(next_random()-16383)>>1, z;
            do {z=next_random()-16383;} while (z<0);
            int longest=std::max({std::abs(x),std::abs(y),z});
            if (!longest) {z=16384;longest=z;}
            const int factor=16384/longest;
            x=int((std::int64_t(x)*factor*50000)>>14);
            y=int((std::int64_t(y)*factor*50000)>>14);
            z=int((std::int64_t(z)*factor*50000)>>14);
            particle.position={eye.x+ex.x*x+ex.y*y+ex.z*z, eye.y+ey.x*x+ey.y*y+ey.z*z,
                               eye.z+ez.x*x+ez.y*y+ez.z*z};
            particle.active=true;
            continue;
        }
        Vec3 delta{particle.position.x-eye.x,particle.position.y-eye.y,particle.position.z-eye.z};
        // Discard far-away slots before narrowing the signed 32-bit retail coordinates.
        if (std::max({std::abs(delta.x),std::abs(delta.y),std::abs(delta.z)})>50100 ||
            steering::length(tables,{int(delta.x),int(delta.y),int(delta.z)})>50000) {
            particle.active=false;
            continue;
        }
        const auto view=view_coordinates(delta,yaw,pitch,roll);
        if (view.z<=0) {particle.active=false;continue;}
        const int x=int(std::floor(256+250/fov_*view.x/view.z));
        const int y=256-int(std::floor(128+250/fov_*view.y/view.z));
        const bool outside = extent_ == 1 ? (x < -50 || x > 562) : (x < 256-306*extent_ || x > 256+306*extent_);
        if (outside || y < -50 || y > 306) {particle.active=false;continue;}
        pixel_particle_[count_]=std::uint8_t(i);
        pixels_[count_++]={x,y,std::max(50,(50000-int(view.z))*255/50000)};
    }
}

void SpaceDust::reproject(Vec3 eye, double yaw, double pitch, double roll) {
    std::size_t kept=0;
    for (std::size_t n=0; n<count_; ++n) {
        const auto& particle=particles_[pixel_particle_[n]];
        const Vec3 delta{particle.position.x-eye.x,particle.position.y-eye.y,particle.position.z-eye.z};
        const auto view=view_coordinates(delta,yaw,pitch,roll);
        if (view.z<=0) continue;
        const int x=int(std::floor(256+250/fov_*view.x/view.z));
        const int y=256-int(std::floor(128+250/fov_*view.y/view.z));
        pixel_particle_[kept]=pixel_particle_[n];
        pixels_[kept++]={x,y,std::max(50,(50000-int(view.z))*255/50000)};
    }
    count_=kept;
}

void SpaceDust::draw(double extend) const {
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(256-256*extend,256+256*extend,252,0,-1,1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glBegin(GL_QUADS);
    for(std::size_t i=0;i<count_;++i) {
        const auto [x,y,brightness]=pixels_[i];
        glColor3ub(brightness,brightness,0);
        glVertex2i(x+9,y-1);glVertex2i(x+10,y-1);
        glVertex2i(x+10,y);glVertex2i(x+9,y);
    }
    glEnd();
}

void draw_space_stars(const std::vector<SpaceStar>& stars, double yaw, double pitch, double roll, double extend, double fov) {
    const double cy = std::cos(yaw), sy = std::sin(yaw);
    const double cp = std::cos(pitch), sp = std::sin(pitch);
    const double cr = std::cos(roll), sr = std::sin(roll);
    // Hor+ widens the 512-column star canvas symmetrically; 1 is the original.
    const double left = 256-256*extend, right = 256+256*extend;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(left, right, 252, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // GP3DSP projects its fixed vectors with H=425 and a PAL vertical scale of 2968/4096.
    glBegin(GL_QUADS);
    for (const auto& star : stars) {
        const double side = cy*star.x - sy*star.z;
        const double along = sy*star.x + cy*star.z;
        const double up = cp*star.y - sp*along;
        const double z = sp*star.y + cp*along;
        if (z <= 0) continue;
        // A wider [Camera] FOVDegrees divides H by its scale (1 is the original).
        const double x = std::floor(265 + 425/fov*(cr*side - sr*up)/z);
        const double y = std::floor(127 - (425.*2968/4096)/fov*(sr*side + cr*up)/z);
        if (x < left || x >= right || y < 0 || y >= 252) continue;
        glColor3ub(star.r, star.g, star.b);
        glVertex2d(x, y); glVertex2d(x + 1, y);
        glVertex2d(x + 1, y + 1); glVertex2d(x, y + 1);
    }
    glEnd();
}

} // namespace woj::mission
