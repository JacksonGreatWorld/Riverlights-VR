// Deterministic, single-view art proof using the app renderer, without a headset or XR runtime.
#define GL_SILENCE_DEPRECATION
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>
#include <png.h>
#include <turbojpeg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <filesystem>
#define LOG(...)                                                                                             \
    do                                                                                                       \
    {                                                                                                        \
        std::printf(__VA_ARGS__);                                                                            \
        std::puts("");                                                                                       \
    } while (0)
using AAssetManager = std::filesystem::path;
struct XrFovf
{
    float angleLeft, angleRight, angleUp, angleDown;
};
#include "Draw.h"
using namespace valley;
int main(int argc, char **argv)
{
    if (argc != 3)
        return 1;
    AAssetManager root(argv[1]);
    std::filesystem::path dest(argv[2]);
    std::filesystem::create_directories(dest);
    CGLPixelFormatAttribute attrs[] = {kCGLPFAOpenGLProfile,
                                       (CGLPixelFormatAttribute)kCGLOGLPVersion_GL4_Core, kCGLPFAAccelerated,
                                       (CGLPixelFormatAttribute)0};
    CGLPixelFormatObj fmt;
    GLint count = 0;
    CGLContextObj ctx;
    if (CGLChoosePixelFormat(attrs, &fmt, &count) || count < 1 || CGLCreateContext(fmt, nullptr, &ctx) ||
        CGLSetCurrentContext(ctx))
        throw std::runtime_error("CGL");
    LOG("art renderer %s", glGetString(GL_RENDERER));
    const bool catalog = std::getenv("RIVERLIGHTS_CATALOG") != nullptr;
    const int width = 1536, height = catalog ? 864 : 960;
    GLuint frame, depth, color;
    glGenFramebuffers(1, &frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    auto storage = [=](GLuint &id, GLenum kind, GLenum point) {
        glGenRenderbuffers(1, &id);
        glBindRenderbuffer(GL_RENDERBUFFER, id);
        glRenderbufferStorage(GL_RENDERBUFFER, kind, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, point, GL_RENDERBUFFER, id);
    };
    storage(depth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT);
    storage(color, GL_RGBA8, GL_COLOR_ATTACHMENT0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("FBO");
    Journey g;
    Draw draw;
    draw.init(&root, g);
    auto view = [&](std::string name, V p, float yaw, float pitch, float hfov, float arm = 3.2f, float rise = 2.08f) {
        g.world.enterZone(Expedition::sector(p));
        g.world.banner = 0;
        g.player = g.focus = p;
        g.yaw = g.body = yaw;
        g.cam = p - front(yaw) * arm + up * rise;
        g.time = 3.0f;
        draw.build(g);
        V look = front(yaw) * std::cos(pitch) + up * std::sin(pitch);
        float half = hfov * pi / 360, vertical = atanf(tanf(half) * height / width);
        glViewport(0, 0, width, height);
        draw.eye(g, g.cam, right(yaw), right(yaw).cross(look), look, {-half, half, vertical, -vertical}, Opening{name=="dawn"?1.53f:Opening::duration});
        int plants=0, trees=0;
        std::array<V, 5> planes{look, right(yaw)+look*tanf(half), look*tanf(half)-right(yaw),
          right(yaw).cross(look)+look*tanf(vertical),look*tanf(vertical)-right(yaw).cross(look)};
        for(auto &[k,patch]:draw.meadows) if(patch.visible(g.cam,planes)) plants+=patch.meadowCount(g.player)/3;
        for(auto p:draw.closeWoods) if(p->visible(g.cam,planes)) trees+=p->count/3;
        LOG("DRAW %s submitted=%zu meadow=%d canopy=%d patches=%zu draws=%d",name.c_str(),draw.submitted,plants,trees,draw.meadows.size(),draw.terrainCalls);
        Bytes rgba(width * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("GL draw error");
        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        png.width = width;
        png.height = height;
        png.format = PNG_FORMAT_RGBA;
        if (!png_image_write_to_file(&png, (dest / (name + ".png")).c_str(), false, rgba.data(), -4 * width,
                                     nullptr))
            throw std::runtime_error("image write");
    };
    // A new detail band must add to the existing field, never relocate it.
    for (int k=0; k<20; ++k)
    {
        V p = Expedition::arrival(k);
        int x = int(std::floor(p.x/Draw::fieldSide)), y = int(std::floor(p.y/Draw::fieldSide));
        std::vector<V> fine;
        for (int tier=0; tier<3; ++tier)
        {
            Draw::MeadowMesh m;
            m.generate(x,y,tier);
            for (unsigned id : m.indices)
                if (id >= m.vertices.size())
                    throw std::runtime_error("bad meadow index");
            for (auto &v : m.vertices)
            {
                if (!std::isfinite(v.p.x+v.p.y+v.p.z) || v.u<0 || v.u>5)
                    throw std::runtime_error("bad meadow vertex");
                if (v.v != 0) continue;
                if (tier == 0) fine.push_back(v.p);
                else if (std::none_of(fine.begin(),fine.end(),[&](V r){return (r-v.p).len()<1e-5f;}))
                    throw std::runtime_error("meadow anchor drift");
            }
        }
    }
    for (int species=0; species<4; ++species)
    {
        Draw::CrownMesh m;
        m.tree({points[0],8,2.8f,.47f,species});
        if (m.ids.size() < 300 || m.ids.size()%3 != 0)
            throw std::runtime_error("missing branches");
        for (auto index : m.ids)
        {
            const auto &v = m.v.at(index);
            if (!std::isfinite(v.p.x+v.p.y+v.p.z) || v.u<0 || v.u>1 || v.v<0 || v.v>1)
                throw std::runtime_error("bad canopy texture coordinates");
        }
    }
    LOG("PASS shared meadow roots at 20 destinations and 4 crown species");
    if (catalog)
    {
        size_t peak = 0;
        for (int i = 0; i < Expedition::count; ++i)
        {
            V p = Expedition::arrival(i);
            if (Expedition::sector(p) != i)
                throw std::runtime_error("wrong arrival");
            view("zone" + std::to_string(i+1), p, Expedition::arrivalYaw(i,p), -.18f, 86);
            if (draw.terrainCalls > 240 || draw.terrainCalls == 0)
                throw std::runtime_error("stream batching");
            peak = std::max(peak, draw.meadows.size());
            for (const auto &[k,patch] : draw.meadows)
            {
                const auto &e = patch.meadowEnds;
                if (patch.level < 0 || patch.level > 2 || e[0]<0 || e[0]>e[1] || e[1]>e[2] ||
                    e[2] != patch.count || (patch.count && !patch.vao))
                    throw std::runtime_error("invalid vegetation upload");
            }
        }
        // Exercise real streaming positions on both sides of a cell boundary.
        for (int i=0; i<=120; ++i)
        {
            float t=i*.51f;
            g.player = floorAt(241.f+std::sin(t*.31f)*4, 494+t);
            draw.streamTerrain(g);
            peak = std::max(peak, draw.meadows.size());
            if (glGetError()!=GL_NO_ERROR)
                throw std::runtime_error("GL stream error");
        }
        LOG("STREAM peak=%zu meadows, uploads=%d drops=%d",peak,draw.tileLoads,draw.tileDrops);
        if (peak>50 || draw.tileDrops < 300)
            throw std::runtime_error("residency budget");
        LOG("PASS 20 arrivals and 121 positions through the grove");
        return 0;
    }
    view("river", points[0], 0, -.27f, 83);
    view("grass", floorAt(26, 166), -.46f, -.37f, 78, 2.65f, 1.32f);
    view("ridge", Expedition::arrival(18), Expedition::arrivalYaw(18, Expedition::arrival(18)), -.32f, 85);
    view("wood", floorAt(204, 403), .24f, -.04f, 84);
    view("fir", floorAt(240, 438), -.23f, -.08f, 84);
    view("edge", floorAt(258, 509), -.52f, -.13f, 84);
    view("orchard", floorAt(32, 161), -.62f, .035f, 82);
    view("alpine", floorAt(233, 526), -.41f, -.12f, 84);
    view("bloom", floorAt(21, 169), .27f, -.41f, 79, 2.05f, .83f);
    view("grove", floorAt(249, 510), .07f, .08f, 82);
    view("warm", Expedition::arrival(1), 0, -.34f, 78);
    return 0;
}
