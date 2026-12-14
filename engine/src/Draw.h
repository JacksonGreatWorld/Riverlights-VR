#pragma once
#include "Traveller.h"
#include "Opening.h"
#ifdef __ANDROID__
#include <android/imagedecoder.h>
#include <android/bitmap.h>
#include <android/asset_manager.h>
#endif
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <memory>
namespace valley
{
using std::string;
using Bytes = std::vector<unsigned char>;
struct Vertex
{
    V p, n;
    float u, v;
    V tint;
};
struct Batch
{
    GLuint vao = 0, buf = 0, idx = 0, tex = 0, detail = 0, arm = 0;
    int count = 0, mode = 0;
    V color{};
    V center{}, radius{};
    void bounds(const unsigned char *data, uint32_t n)
    {
        V lo{1e6, 1e6, 1e6}, hi{-1e6, -1e6, -1e6};
        for (uint32_t k = 0; k < n; ++k)
        {
            V p;
            memcpy(&p, data + 32 * k, sizeof p);
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
        center = (hi + lo) * .5f;
        radius = (hi - lo) * .5f + V{.1f, .1f, .1f}; // Include sway at grass and needle tips.
    }
    bool visible(V eye, const std::array<V, 5> &planes) const
    {
        V offset = center - eye;
        for (auto n : planes)
            if (offset.dot(n) + std::abs(n.x) * radius.x + std::abs(n.y) * radius.y +
                    std::abs(n.z) * radius.z <
                0)
                return false;
        return true;
    }
    float range = 0;
};
struct Art
{
    std::vector<Vertex> vertices;
    void tri(V a, V b, V c, V d)
    {
        V n = (b - a).cross(c - a).unit();
        for (auto p : {a, b, c})
            vertices.push_back({p, n, 0, 0, d});
    }
    void bar(V a, V b, float r, float end, V color, int sides = 8)
    {
        V t = (b - a).unit();
        V i = t.cross(std::abs(t.z) > .9f ? V{1, 0, 0} : up).unit(), j = t.cross(i);
        V prev = i;
        for (int k = 1; k <= sides; k++)
        {
            float angle = 2 * pi * k / sides;
            V q = i * std::cos(angle) + j * std::sin(angle);
            V x = a + prev * r, y = a + q * r, z = b + q * end, w = b + prev * end;
            tri(x, y, z, color);
            tri(x, z, w, color);
            tri(a, y, x, color);
            tri(b, w, z, color);
            prev = q;
        }
    }
    void loop(V o, V x, V y, float radius, float width, V c, int steps = 28)
    {
        V a = o + x * radius;
        for (int i = 1; i <= steps; i++)
        {
            float t = i * 2 * pi / steps;
            V b = o + (x * std::cos(t) + y * std::sin(t)) * radius;
            bar(a, b, width, width, c, 5);
            a = b;
        }
    }
    void gem(V o, float size, V c)
    {
        bar(o - up * size, o, size * .04f, size * .61f, c, 6);
        bar(o, o + up * size, size * .61f, size * .04f, c, 6);
    }
    void quad(V o, V x, V y, float v0, float v1)
    {
        for (int id : {0, 1, 2, 0, 2, 3})
        {
            float u = id == 1 || id == 2, v = id >= 2;
            vertices.push_back({o + x * (2 * u - 1) + y * (1 - 2 * v), up, u, v ? v1 : v0, {}});
        }
    }
};
constexpr V gold{.98f, .67f, .21f}, aqua{.23f, .99f, .87f}, slate{.07f, .16f, .205f}, brass{.84f, .49f, .15f};
#include "CampArt.h"
#include "AtlasArt.h"
struct Draw
{
    AAssetManager *assets = nullptr;
    size_t submitted = 0, total = 0;
    GLuint program = 0, stream = 0, vao = 0, skyVao = 0, journal = 0, crest = 0, wordmark = 0;
    GLint locMode, locTint, locEye, locSide, locTop, locForward, locFrustum, locTime, locDawn;
    std::vector<Batch> batches;
    std::map<string, GLuint> images;
    GLfloat anisotropy = 1;
    Art figure, shine, shadow, flames;
    GLint locFire = -1, locShake = -1;
    void loadCamp()
    {
        Art bark, leaves, rocks;
        CampArt::tree(bark, leaves);
        CampArt::site(rocks, bark);
        auto uploadCamp = [&](const Art &mesh, int mode) {
            Batch b;
            b.mode = mode;
            b.tex = images.at(mode == 22 ? "Tree_Leaves" : mode == 21 ? "Tree_Branches" : "white");
            b.count = int(mesh.vertices.size());
            b.center = {34, 162, 14};
            b.radius = {8, 5, 7};
            total += b.count / 3;
            layout(b.vao, b.buf, true);
            glBufferData(GL_ARRAY_BUFFER, b.count * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);
            std::vector<GLuint> ids(b.count);
            for (int i = 0; i < b.count; i++)
                ids[i] = i;
            glGenBuffers(1, &b.idx);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b.idx);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.count * sizeof(GLuint), ids.data(), GL_STATIC_DRAW);
            batches.push_back(b);
        };
        uploadCamp(bark, 21);
        uploadCamp(leaves, 22);
        uploadCamp(rocks, 23);
    }
#ifndef __ANDROID__
#include "MacAssets.h"
#else
    Bytes read(const string &path, bool missing = false)
    {
        std::unique_ptr<AAsset, decltype(&AAsset_close)> a(
            AAssetManager_open(assets, path.c_str(), AASSET_MODE_BUFFER), AAsset_close);
        if (!a)
        {
            if (missing)
                return {};
            throw std::runtime_error("asset " + path);
        }
        Bytes data(AAsset_getLength(a.get()));
        if (AAsset_read(a.get(), data.data(), data.size()) != int(data.size()))
            throw std::runtime_error("short read " + path);
        return data;
    }
    GLuint image(const string &name)
    {
        if (images.count(name))
            return images.at(name);
        auto buf = read(name + ".png", true);
        if (buf.empty())
            buf = read(name + ".jpg", true);
        if (buf.empty())
            return 0;
        AImageDecoder *dec = nullptr;
        if (AImageDecoder_createFromBuffer(buf.data(), buf.size(), &dec) != ANDROID_IMAGE_DECODER_SUCCESS)
            throw std::runtime_error(name);
        auto header = AImageDecoder_getHeaderInfo(dec);
        int w = AImageDecoderHeaderInfo_getWidth(header), h = AImageDecoderHeaderInfo_getHeight(header);
        if (AImageDecoder_setAndroidBitmapFormat(dec, ANDROID_BITMAP_FORMAT_RGBA_8888) !=
            ANDROID_IMAGE_DECODER_SUCCESS)
        {
            AImageDecoder_delete(dec);
            throw std::runtime_error("pixel format " + name);
        }
        AImageDecoder_setUnpremultipliedRequired(dec, true);
        Bytes pixels(size_t(w) * h * 4);
        int rc = AImageDecoder_decodeImage(dec, pixels.data(), 4 * w, pixels.size());
        AImageDecoder_delete(dec);
        if (rc)
            throw std::runtime_error("texture " + name);
        return upload(name, w, h, pixels);
    }
#endif
    GLuint upload(const string &name, int w, int h, const Bytes &pixels)
    {
        GLuint id;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        if (name == "Glyphs" || name == "Brocade")
        {
            // Both 3072 pages use only one channel. Retain identical mip filtering at 1/4 the VRAM.
            Bytes plane(size_t(w) * h);
            const size_t channel = name == "Glyphs" ? 3 : 0;
            for (size_t j = 0; j < plane.size(); ++j)
                plane[j] = pixels[4 * j + channel];
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, plane.data());
        }
        else
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        if (anisotropy > 1 && (name == "Path" || name == "Grass" || name == "Riverlights_Weathered_Larch"))
            glTexParameterf(GL_TEXTURE_2D, 0x84FE /* TEXTURE_MAX_ANISOTROPY_EXT */, anisotropy);
        glGenerateMipmap(GL_TEXTURE_2D);
        return images[name] = id;
    }
    GLuint shader(GLenum kind, const char *path)
    {
        auto buf = read(path);
        buf.push_back(0);
        const GLchar *code = (const char *)buf.data();
        GLuint sh = glCreateShader(kind);
        glShaderSource(sh, 1, &code, nullptr);
        glCompileShader(sh);
        int ok;
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            char s[2048]{};
            glGetShaderInfoLog(sh, sizeof s, nullptr, s);
            throw std::runtime_error(s);
        }
        return sh;
    }
    void layout(GLuint &v, GLuint &b, bool dynamic)
    {
        glGenVertexArrays(1, &v);
        glBindVertexArray(v);
        glGenBuffers(1, &b);
        glBindBuffer(GL_ARRAY_BUFFER, b);
        int stride = dynamic ? sizeof(Vertex) : 32;
        for (int i = 0; i < (dynamic ? 4 : 3); i++)
        {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, i == 2 ? 2 : 3, GL_FLOAT, GL_FALSE, stride,
                                  (void *)(uintptr_t)(i == 3 ? 32 : i * 12));
        }
    }
#include "Stream.h"
    Traveller traveller;
    Batch hero;
    GLint locRig, locMotion;
    void loadTraveller()
    {
        auto bytes = read("traveller.bin");
        uint32_t header[3];
        if (bytes.size() < 12 || memcmp(bytes.data(), "RLT1", 4))
            throw std::runtime_error("traveller format");
        memcpy(header, bytes.data(), 12);
        size_t stride = 12 * sizeof(float), size = header[1] * stride;
        if (header[1] > 60000 || header[2] > 240000 || bytes.size() != 12 + size + header[2] * 4)
            throw std::runtime_error("traveller mesh");
        hero.tex = image("Frost");
        hero.detail = image("Frost_N");
        hero.arm = image("Brocade");
        if (!hero.tex || !hero.detail || !hero.arm)
            throw std::runtime_error("traveller materials");
        hero.count = header[2];
        glGenVertexArrays(1, &hero.vao);
        glBindVertexArray(hero.vao);
        glGenBuffers(1, &hero.buf);
        glBindBuffer(GL_ARRAY_BUFFER, hero.buf);
        glBufferData(GL_ARRAY_BUFFER, size, bytes.data() + 12, GL_STATIC_DRAW);
        for (int j = 0; j < 5; j++)
        {
            constexpr int offsets[] = {0, 3, 6, 8, 11};
            glEnableVertexAttribArray(j);
            glVertexAttribPointer(j,
                                  j == 2   ? 2
                                  : j == 4 ? 1
                                           : 3,
                                  GL_FLOAT, GL_FALSE, stride, (void *)(uintptr_t)(offsets[j] * 4));
        }
        glGenBuffers(1, &hero.idx);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, hero.idx);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, hero.count * 4, bytes.data() + 12 + size, GL_STATIC_DRAW);
        locRig = glGetUniformLocation(program, "rig[0]");
        locMotion = glGetUniformLocation(program, "motion");
        if (locRig < 0 || locMotion < 0)
            throw std::runtime_error("traveller pose");
    }
    void showTraveller(const Journey &g)
    {
        glUniform1i(locMode, 19);
        glUniformMatrix4fv(locRig, 17, GL_FALSE, traveller.palette.data());
        glUniform2f(locMotion, std::min(1.f, g.vel.len() / 5.f), g.glide ? 1.f : 0.f);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, hero.detail);
        glActiveTexture(GL_TEXTURE12);
        glBindTexture(GL_TEXTURE_2D, hero.arm);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hero.tex);
        glBindVertexArray(hero.vao);
        glDrawElements(GL_TRIANGLES, hero.count, GL_UNSIGNED_INT, nullptr);
    }
    // A tightly cropped second depth map follows the moving rig. Render it once
    // per game tick; the two eyes sample the exact same pose and sun projection.
    GLuint actorFbo = 0, actorMap = 0, blankDepth = 0;
    GLint locBaking = -1, locActor = -1, locViewOrigin = -1;
    void createActorMap()
    {
        GLint previous;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        glActiveTexture(GL_TEXTURE13);
        glGenTextures(1, &actorMap);
        glBindTexture(GL_TEXTURE_2D, actorMap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, 384, 384, 0, GL_DEPTH_COMPONENT,
                     GL_UNSIGNED_SHORT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glGenFramebuffers(1, &actorFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, actorFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, actorMap, 0);
        GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("moving shadow buffer");
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glActiveTexture(GL_TEXTURE0);
    }
    void actorShadow(const Journey &g)
    {
        GLint previous;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        glUseProgram(program);
        glUniform3fv(locActor, 1, &g.player.x);
        glUniform1f(locTime, g.time);
        glActiveTexture(GL_TEXTURE13);
        glBindTexture(GL_TEXTURE_2D, blankDepth);
        glBindFramebuffer(GL_FRAMEBUFFER, actorFbo);
        glViewport(0, 0, 384, 384);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUniform1i(locBaking, 2);
        showTraveller(g);
        glUniform1i(locBaking, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glActiveTexture(GL_TEXTURE13);
        glBindTexture(GL_TEXTURE_2D, actorMap);
        glActiveTexture(GL_TEXTURE0);
    }
    // One view shared by the two eyes. The saved basis reprojects the banks
    // while the viewer turns. Flow and highlights still update every eye frame.
    static constexpr int riverWidth = 640, riverHeight = 400;
    GLuint riverFbo = 0, riverMap = 0;
    GLint locRiverPass, locRiverOrigin, locRiverX, locRiverY, locRiverDir;
    bool riverChecked = false, riverValid = false, riverValidLogged = false;
    V riverOrigin{}, riverLook{}, riverUp{};
    float riverTime = -1.f;
    void createRiverMap()
    {
        auto loc = [&](const char *name) { return glGetUniformLocation(program, name); };
        glUniform1i(loc("riverMap"), 15);
        locRiverPass = loc("riverPass");
        locRiverOrigin = loc("riverOrigin");
        locRiverX = loc("riverX");
        locRiverY = loc("riverY");
        locRiverDir = loc("riverDir");
        GLint previous;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        glActiveTexture(GL_TEXTURE15);
        glGenTextures(1, &riverMap);
        glBindTexture(GL_TEXTURE_2D, riverMap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, riverWidth, riverHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        GLuint depth;
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, riverWidth, riverHeight);
        glGenFramebuffers(1, &riverFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, riverFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, riverMap, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("river reflection buffer");
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glActiveTexture(GL_TEXTURE0);
    }
    void reflectRiver(const Journey &g, V side, V top, V look, const XrFovf &fov)
    {
        if (riverChecked)
            return;
        riverChecked = true;
        const float w = 1.24f * std::max(-tanf(fov.angleLeft), tanf(fov.angleRight));
        const float h = 1.24f * std::max(-tanf(fov.angleDown), tanf(fov.angleUp));
        // Conservative bounds on 8 m reaches, including the bend and opposite eye.
        float nearest = 86.f, level = 0;
        for (float y = -204; y <= 812; y += 8)
        {
            // The terrain covers the river completely between the two reaches.
            if ((y > 76 && y < 212) || std::abs(g.cam.y - y) > nearest)
                continue;
            V water{river(y), y, -1.85f + .7f * std::sin(y * .007f)};
            V v = water - g.cam;
            float d = v.dot(look);
            if (d < -18 || std::abs(v.dot(side)) > (d + 18) * w + 18 ||
                std::abs(v.dot(top)) > (d + 18) * h + 18)
                continue;
            if (v.len() < nearest)
            {
                nearest = v.len();
                level = water.z;
            }
        }
        if (nearest >= 86 || g.cam.z < level)
        {
            glUniform1i(locRiverPass, 0);
            return;
        }
        // Refresh on large viewpoint changes. Small translations need at most
        // 30 updates/sec, and a stationary viewer reuses the static scenery.
        const float delta = (g.cam - riverOrigin).len();
        if (riverValid && riverLook.dot(look) > .992f && riverUp.dot(top) > .992f &&
            (delta < .045f || (delta < .28f && g.time - riverTime < .033f && g.time >= riverTime)))
        {
            glUniform1i(locRiverPass, 1);
            return;
        }
        riverTime = g.time;
        riverValid = true;
        riverLook = look;
        riverUp = top;
        riverOrigin = g.cam;
        V pos{g.cam.x, g.cam.y, 2 * level - g.cam.z};
        side.z *= -1;
        top.z *= -1;
        look.z *= -1;
        V sx = side * (.5f / w), sy = top * (.5f / h);
        GLint previous, viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glActiveTexture(GL_TEXTURE15);
        glBindTexture(GL_TEXTURE_2D, images.at("white"));
        glActiveTexture(GL_TEXTURE0);
        glBindFramebuffer(GL_FRAMEBUFFER, riverFbo);
        glViewport(0, 0, riverWidth, riverHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUniform1i(locRiverPass, 2);
        if (!riverValidLogged)
        {
            LOG("RIVER_REFLECTION %dx%d shared stereo", riverWidth, riverHeight);
            riverValidLogged = true;
        }
        glUniform3fv(locRiverOrigin, 1, &pos.x);
        glUniform3fv(locRiverX, 1, &sx.x);
        glUniform3fv(locRiverY, 1, &sy.x);
        glUniform3fv(locRiverDir, 1, &look.x);
        glUniform3fv(locEye, 1, &pos.x);
        glUniform3fv(locViewOrigin, 1, &g.cam.x);
        glUniform3fv(locSide, 1, &side.x);
        glUniform3fv(locTop, 1, &top.x);
        glUniform3fv(locForward, 1, &look.x);
        glUniform4f(locFrustum, -w, w, -h, h);
        std::array<V, 5> planes{look, side + look * w, look * w - side, top + look * h, look * h - top};
        drawTerrain(g, pos, planes, true);
        for (const auto &b : batches)
        {
            if (b.range || b.mode == 3 || b.mode == 12 || b.center.z + b.radius.z < level - .2f ||
                !b.visible(pos, planes))
                continue;
            glUniform1i(locMode, b.mode);
            glUniform3fv(locTint, 1, &b.color.x);
            glBindTexture(GL_TEXTURE_2D, b.tex);
            glBindVertexArray(b.vao);
            glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, nullptr);
        }
        glBindVertexArray(skyVao);
        glUniform1i(locMode, 5);
        glDrawArrays(GL_TRIANGLES, 0, 3);
#ifdef __ANDROID__
        GLenum depth = GL_DEPTH_ATTACHMENT;
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
#endif
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glActiveTexture(GL_TEXTURE15);
        glBindTexture(GL_TEXTURE_2D, riverMap);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(locRiverPass, 1);
    }
    void bakeShadows()
    {
        // Static architecture and trees. The tiny moving grass blades use root occlusion.
        GLint previous;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        GLuint fbo, depth;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(1, &depth);
        glBindTexture(GL_TEXTURE_2D, depth);
        GLint maxSize;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        int pixels = std::min(maxSize, 3072);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, pixels, pixels, 0, GL_DEPTH_COMPONENT,
                     GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
        GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("shadow buffer");
        glViewport(0, 0, pixels, pixels);
        glEnable(GL_DEPTH_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.25f, 2);
        auto baking = glGetUniformLocation(program, "baking");
        // A complete depth sampler is required even for the pass that does not read it.
        GLuint dummy;
        glActiveTexture(GL_TEXTURE8);
        glGenTextures(1, &dummy);
        glBindTexture(GL_TEXTURE_2D, dummy);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, 1, 1, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(baking, 1);
        for (const auto &b : batches)
        {
            if (b.range || b.mode == 3 || b.mode == 12 || b.mode == 18)
                continue;
            glUniform1i(locMode, b.mode);
            glBindTexture(GL_TEXTURE_2D, b.tex);
            glBindVertexArray(b.vao);
            glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, nullptr);
        }
        glUniform1i(baking, 0);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glDeleteFramebuffers(1, &fbo);
        blankDepth = dummy;
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, depth);
        glActiveTexture(GL_TEXTURE0);
    }
    void init(AAssetManager *a, Journey &game)
    {
        assets = a;
        GLint extensionCount = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
        for (GLint i = 0; i < extensionCount; ++i)
        {
            const auto *ext = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, i));
            if (ext && std::strcmp(ext, "GL_EXT_texture_filter_anisotropic") == 0)
            {
                glGetFloatv(0x84FF /* MAX_TEXTURE_MAX_ANISOTROPY_EXT */, &anisotropy);
                anisotropy = std::min(4.f, anisotropy);
                break;
            }
        }
        program = glCreateProgram();
        for (auto sh : {shader(GL_VERTEX_SHADER, "scene.vert"), shader(GL_FRAGMENT_SHADER, "scene.frag")})
        {
            glAttachShader(program, sh);
            glDeleteShader(sh);
        }
        glLinkProgram(program);
        int ok;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char log[2048]{};
            glGetProgramInfoLog(program, sizeof log, nullptr, log);
            throw std::runtime_error(log);
        }
        glUseProgram(program);
        auto uniform = [&](const char *s) { return glGetUniformLocation(program, s); };
        locMode = uniform("mode");
        locTint = uniform("tint");
        locEye = uniform("eye");
        locSide = uniform("side");
        locTop = uniform("top");
        locForward = uniform("forward");
        locFrustum = uniform("frustum");
        locTime = uniform("clockTime");
        locDawn = uniform("dawn");
        locFire = uniform("fireCenter");
        locShake = uniform("treeShake");
        V fire = hearth() + up * .51f;
        glUniform3fv(locFire, 1, &fire.x);
        GLuint white = upload("white", 1, 1, {255, 255, 255, 255});
        glUniform1i(uniform("detail"), 1);
        glUniform1i(uniform("sunDepth"), 8);
        glUniform1i(uniform("actorDepth"), 13);
        locBaking = uniform("baking");
        locActor = uniform("actor");
        locViewOrigin = uniform("viewOrigin");
        createActorMap();
        createRiverMap();
        auto map = [&](int slot, const char *key, const char *name) {
            glUniform1i(uniform(key), slot);
            glActiveTexture(GL_TEXTURE0 + slot);
            if (!image(name))
                throw std::runtime_error(name);
        };
        map(9, "stoneARM", "Crag_ARM");
        map(10, "stoneN", "Crag_N");
        map(11, "trailARM", "Path_ARM");
        map(12, "surfaceARM", "Ruins_wall_ARM");
        map(14, "woodland", "Woodland");
        int unit = 2;
        for (auto pair : {std::pair{"skyMap", "Sky"},
                          {"grassMap", "Grass"},
                          {"grassN", "Grass_N"},
                          {"pathMap", "Path"},
                          {"pathN", "Path_N"},
                          {"stone", "Crag"}})
        {
            glUniform1i(uniform(pair.first), unit);
            glActiveTexture(GL_TEXTURE0 + unit++);
            if (!image(pair.second))
                throw std::runtime_error(pair.second);
        }
        glActiveTexture(GL_TEXTURE0);
        auto field = read("heights.bin");
        Elevation::load(field.data(), field.size());
        auto bytes = read("valley.bin");
        size_t offset = 0;
        auto block = [&](size_t n) {
            size_t start = offset;
            offset += n;
            if (offset > bytes.size())
                throw std::runtime_error("scene truncated");
            return bytes.data() + start;
        };
        uint32_t header[3];
        memcpy(header, block(12), 12);
        if (memcmp(header, "RL02", 4) || header[1] > 3000 || header[2] > 4000)
            throw std::runtime_error("stage format");
        game.solids.resize(header[2]);
        size_t size = sizeof(Solid) * header[2];
        memcpy(game.solids.data(), block(size), size);
        for (unsigned k = 0; k < header[1]; k++)
        {
            string name((const char *)block(40), 40);
            name.resize(name.find('\0'));
            Batch b;
            uint32_t n;
            memcpy(&n, block(4), 4);
            memcpy(&b.count, block(4), 4);
            memcpy(&b.color, block(12), 12);
            auto data = block(n * 32);
            if (name == "Haze_Ridge" || name == "Alpine" || name == "Grove")
            {
                if (name == "Grove")
                    readTrees(data, n);
                block(b.count * 4);
                continue;
            }
            b.tex = image(name);
            b.mode = b.tex ? 1 : 0;
            b.detail = white;
            if (name == "Jade_Water")
            {
                b.mode = 3;
                b.detail = image("Riverbed");
                if (!b.detail)
                    throw std::runtime_error("riverbed atlas");
            }
            if (name.find("Valley_") == 0)
                b.mode = 9;
            if (name == "Tree_Leaves" || name == "Tree_Branches" || name == "Tree_Distance_Atlas" ||
                name == "Dandelion" || name == "Fir_Twig")
                b.mode = 2;
            if (name == "Sedge")
                b.mode = 10;
            if (name == "Fir_Crown")
                b.mode = 11;
            if (name == "Crag")
                b.mode = 13;
            if (name == "Mossy_Boulders" || name.find("Ruins_") == 0 || name == "Riverlights_Weathered_Larch")
            {
                b.mode = name == "Riverlights_Weathered_Larch" ? 15 : 14;
                b.detail = image(name + "_N");
                b.arm = image(name + "_ARM");
                if (!b.detail || !b.arm)
                    throw std::runtime_error("missing normal " + name);
            }
            if (name == "Riverlights_Blue_Slate")
                b.mode = 16;
            if (name == "Riverlights_Oxidized_Brass")
                b.mode = 17;
            if (!b.tex && (b.mode == 2 || b.mode == 3 || b.mode == 9 || (b.mode >= 13 && b.mode <= 15)))
                throw std::runtime_error("missing albedo " + name);
            if (!b.tex)
                b.tex = white;
            if (name == "Dandelion" || name == "Sedge" || name.find("Flower_") == 0)
            {
                // Retain the detailed scanned flowers through the foreground.
                // Further away the streamed meadow carries the same colour accents.
                b.range = name == "Dandelion" ? 23.f : 32.f;
            }
            b.bounds(data, n);
            total += b.count / 3;
            layout(b.vao, b.buf, false);
            glBufferData(GL_ARRAY_BUFFER, n * 32, data, GL_STATIC_DRAW);
            glGenBuffers(1, &b.idx);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b.idx);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.count * 4, block(b.count * 4), GL_STATIC_DRAW);
            batches.push_back(b);
        }
        if (bytes.size() != offset)
            throw std::runtime_error("scene size");
        if (!image("Grove") || !image("Alpine") || !image("Boughs"))
            throw std::runtime_error("world atlases");
        loadCamp();
        startTerrain();
        layout(vao, stream, true);
        glGenVertexArrays(1, &skyVao); // Sky uses gl_VertexID only, even before the stream has data.
        loadTraveller();
        journal = image("Glyphs");
        crest = image("DawnWings");
        wordmark = image("Title");
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, white);
        glActiveTexture(GL_TEXTURE0);
        bakeShadows();
        if (!journal || !crest || !wordmark || glGetError())
            throw std::runtime_error("scene GPU upload");
        LOG("SCENE_READY %zu batches %zu textures %zu colliders aniso=%.1f", batches.size(), images.size(),
            game.solids.size(), anisotropy);
    }
    void build(const Journey &g)
    {
        streamTerrain(g);
        riverChecked = false;
        flames.vertices.clear();
        figure.vertices.clear();
        shine.vertices.clear();
        shadow.vertices.clear();
        auto &f = figure;
        auto &l = shine;
        V p = g.player, dir = front(g.body), r = right(g.body);
        traveller.pose(g);
        actorShadow(g);
        glUniform1f(locShake, g.shake * .148f * std::sin(25 * g.shake));
        AtlasArt::objects(g, figure, shine, traveller.hands[1]);
        if (g.world.inside)
            return;
        if ((p - points[0]).flat().len() < 86)
            CampArt::moving(g, figure, shine, shadow, flames, traveller.hands[1]);
        const V cloth{.046f, .34f, .40f}, linen{.98f, .85f, .57f}, red{.92f, .205f, .085f};
        const V hide{.29f, .134f, .082f}, indigo{.078f, .134f, .215f};
        for (int i : {-1, 1})
        {
            V hand = traveller.hands[i > 0];
            if (g.glideMix > .015f)
            {
                float open = .08f + .92f * Journey::ramp(g.glideMix);
                V root = p + up * (1.48f + .84f * open);
                auto sail = [&](float span, float chord) {
                    float bow = std::sin(pi * span);
                    return root + r * (span * 1.72f * i * open) +
                           dir * ((.51f - .85f * span * span - chord * (1.27f - span * .95f)) * open) +
                           up *
                               (.16f * bow - .26f * span * span - .26f * chord + .08f * std::sin(pi * chord));
                };
                for (int k = 0; k < 10; ++k)
                {
                    float t = k * .1f, u = t + .1f;
                    for (int j = 0; j < 5; ++j)
                    {
                        float v = j * .2f, end = v + .2f;
                        V c = j == 4 ? red : j == 0 || k == 9 ? cloth : k % 2 ? linen : gold;
                        V a = sail(t, v), b = sail(u, v), d = sail(t, end), e = sail(u, end);
                        if (i > 0)
                            std::swap(b, d);
                        f.tri(a, b, d, c);
                        f.tri(b, e, d, c);
                    }
                    f.bar(sail(t, 0), sail(u, 0), .027, .025, hide);
                    f.bar(sail(t, 1), sail(u, 1), .014, .014, brass);
                }
                f.bar(hand, sail(.86f, .15f), .011, .011, linen);
                f.bar(hand, sail(.35f, .68f), .011, .011, linen);
                f.bar(hand, sail(.17f, .26f), .016, .017, brass);
            }
        }
        if ((p - points[0]).flat().len() > 235)
            return;
        // The mill on the far bank doubles as a wind vane for the gliding route.
        const V roof{113, 243, 44.15f}, east{1, 0, 0}, north{0, 1, 0};
        V finial = roof + up * 11.1f;
        f.bar(roof - up * .33f, roof + up * .32f, 9.4f, 9.6f, hide, 24);
        f.bar(roof + up * .32f, roof + up * 2.05f, 9.6f, 6.65f, cloth, 24);
        f.bar(roof + up * 2.f, roof + up * 2.32f, 6.76f, 6.81f, brass, 24);
        f.bar(roof + up * 2.32f, roof + up * 6.f, 6.5f, 4.7f, indigo, 24);
        f.bar(roof + up * 6.f, finial, 5.4f, .10f, cloth, 24);
        for (int i = 0; i < 12; ++i)
        {
            V axis = front(i * pi / 6);
            V frame = roof + axis * 6.45f + up * 2.32f;
            V top = roof + axis * 4.86f + up * 6.f;
            f.bar(frame, top, .14f, .14f, brass);
            l.bar(frame - axis * .16f, top - axis * .16f, .36f, .28f, gold);
            f.bar(top + axis * .53f, finial, .078f, .037f, brass);
        }
        V mill = roof - east * 10.f + up * 3.5f;
        f.bar(mill, mill + east * 6.f, .73f, .92f, hide, 16);
        f.bar(mill, mill - east * .66f, .68f, .38f, brass, 16);
        for (int i = 0; i < 4; ++i)
        {
            float angle = g.time * .26f + pi * i / 2;
            V ray = up * std::cos(angle) + north * std::sin(angle);
            V width = ray.cross(east);
            f.bar(mill, mill + ray * 10.4f, .19f, .11f, hide);
            for (int k = 0; k < 7; ++k)
            {
                V a = mill + ray * (2.f + k * 1.15f), b = a + ray * 1.15f;
                V edge = width * (1.37f + .125f * k) + east * .33f;
                V c = k == 0 || k == 5 ? red : linen;
                f.tri(a, b, b + edge, c);
                f.tri(b + edge, a + edge, a, c);
                f.bar(b, b + edge, .053f, .044f, hide, 5);
            }
        }
        auto pennant = [&](V anchor, V wind, float scale) {
            f.bar(anchor - up * .48f, anchor + up * (2.f * scale), .056f * scale, .043f * scale, hide);
            f.gem(anchor + up * (2.1f * scale), .13f * scale, gold);
            auto clothPoint = [&](float t, float v) {
                float ripple = std::sin(7 * t - g.time * 2.8f);
                return anchor + (wind * (1.76f * t) + wind.cross(up) * (.20f * t * ripple) +
                                 up * (1.86f - v * (.71f - .23f * t) - .19f * t + .091f * ripple * t)) *
                                    scale;
            };
            for (int k = 0; k < 14; ++k)
            {
                float t = k / 14.f, end = (k + 1) / 14.f;
                V dye = k == 2 || k == 11 ? gold : red;
                f.tri(clothPoint(t, 0), clothPoint(end, 0), clothPoint(t, 1), dye);
                f.tri(clothPoint(end, 0), clothPoint(end, 1), clothPoint(t, 1), dye);
            }
        };
        pennant({ridgeEnd - .48f, ridgeY + .98f, ridgeTop(ridgeEnd - .48f, ridgeY + .98f)}, east, .83f);
        pennant(finial, north, 2.8f);
        pennant({27.8f, 170, 16.56f}, east, 1.29f);
        pennant({18, 225, 7.41f}, east, 1.6f);
        pennant(points[4] + V{1.42f, 2.45f, 2.92f}, north, 1.34f);
        V base = floorAt(p.x, p.y) + up * .035f;
        if (p.z - base.z < .34f)
            for (int i = 0; i < 20; i++)
            {
                shadow.vertices.push_back({base, up, 0, 0, {}});
                for (int j : {i, i + 1})
                {
                    V d = front(j * pi / 10);
                    shadow.vertices.push_back(
                        {floorAt(base.x + .29f * d.x, base.y + .29f * d.y) + up * .035f, up, d.x, d.y, {}});
                }
            }
        if (g.energy < .99f)
            for (int i = 0; i < 20 * g.energy; i++)
            {
                float t = i * pi / 10;
                V a = p - dir * .32f + up * .782f;
                l.bar(a + (r * std::sin(t) + up * std::cos(t)) * .14f,
                      a + (r * std::sin(t + .30f) + up * std::cos(t + .30f)) * .14f, .013, .013,
                      g.tired ? V{1, .2, .1} : gold, 4);
            }
        for (int i = 1; i <= 4; i++)
        {
            V location = points[i] + (i == 4 ? V{0, 2.45f, 2.35f} : up * 1.39f);
            bool on = g.trial.IsLit(static_cast<Site>(i - 1));
            l.gem(location, (i == 4 ? .52f : .30f) + .035f * std::sin(g.time * 2), on ? aqua : gold);
            if (i != 4)
            {
                V spin = right(g.time * .63f + i);
                f.loop(location, spin, up, .40f, .017f, brass, 18);
                f.loop(location, {1, 0, 0}, {0, 1, 0}, .34f, .016f, brass, 16);
                for (int sign : {-1, 1})
                    l.gem(location + spin * (.40f * sign), .069f, on ? gold : aqua);
                V cap = location + up * .64f;
                f.bar(cap, cap + up * .071f, .77, .69, slate, 8);
                f.bar(cap + up * .071f, cap + up * .40f, .69, .084, cloth, 8);
                f.bar(cap + up * .40f, cap + up * .54f, .09, .03, gold, 8);
                f.loop(cap, {1, 0, 0}, {0, 1, 0}, .77f, .027f, brass, 8);
            }
            if (!on)
            {
                V marker = location + up * (2.05f + .18f * std::sin(g.time * 2 + i));
                l.gem(marker, .24f, gold);
            }
            else
            {
                for (int k = 0; k < 10; k++)
                {
                    float t = g.time + k * 2.4f;
                    l.gem(location + front(t) * .49f + up * std::fmod(g.time + .31f * k, 3.f), .066f, aqua);
                }
            }
        }
        if (g.trial.Carry() != -1)
        {
            l.loop(points[2] + V{0, -.3f, 1.39f}, {1, 0, 0}, up, .82f, .024f, aqua, 22);
            l.gem(g.gripTarget(), .13f, aqua);
        }
        for (int i = 0; i < 2; i++)
        {
            float sign = i ? 1 : -1;
            bool held = g.trial.Carry() == i, attached = g.trial.Attached(i);
            V hub = held       ? g.gripTarget()
                    : attached ? points[2] + V{0, -.25f, 1.39f}
                               : wing(i) + up * (1 + .13f * std::sin(g.time * 3));
            float t = attached ? (g.trial.IsLit(Site::WillowBend) ? g.time * 3 : 0) : g.time;
            V axis = V{std::cos(t), 0, std::sin(t)} * sign, edge = V{-std::sin(t), 0, std::cos(t)} * .25f;
            V blade = hub + axis * .9f;
            for (int k = 0; k < 5; ++k)
            {
                V a = hub + axis * (.12f + k * .14f), b = a + axis * .165f;
                V crest = edge * (.68f + .12f * k);
                f.tri(a - edge * .3f, b - edge * .3f, b + crest, k % 2 ? brass : gold);
                f.tri(a - edge * .3f, b + crest, a + crest * .78f, k % 2 ? brass : gold);
                f.bar(a, b + crest, .014, .009, hide, 5);
            }
            f.bar(hub, blade, .028, .018, brass);
            l.bar(hub, blade, .014, .012, aqua);
            l.gem(blade, .071, aqua);
            if (!held && !attached)
                l.loop(wing(i) + up * .14f, {1, 0, 0}, {0, 1, 0}, .58f, .03f, gold);
        }
        if (!g.trial.IsLit(Site::StoneLookout))
            l.loop(points[3] + V{0, -1.1f, 1.91f}, {1, 0, 0}, up, .79f, .056f, gold);
        if (g.trial.IsLit(Site::Final))
        {
            V dest = tower() + up * 2.5f;
            l.loop(dest, {0, 1, 0}, up, 2.4f, .095f, g.trial.Finished() ? aqua : gold, 40);
            for (int k = 0; k < 38; k++)
            {
                float t = g.time * 1.3f + k * 2.4f;
                l.gem(dest + front(t) * (g.trial.Finished() ? 3.8f : 1.5f) +
                          up * std::fmod(g.time + k * .45f, 7.f),
                      .11f, aqua);
            }
        }
    }
    void drawArt(const Art &art, int mode)
    {
        glUniform1i(locMode, mode);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, stream);
        glBufferData(GL_ARRAY_BUFFER, art.vertices.size() * sizeof(Vertex), art.vertices.data(),
                     GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, art.vertices.size());
    }
    void dawn(const Journey &g, const Opening &intro)
    {
        const float t = intro.elapsed;
        glUniform2f(locDawn, t, 1 - Journey::ramp(intro.skip));
        glBindVertexArray(skyVao);
        glUniform1i(locMode, 25);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // The plane is tied to the spawn, never to either eye or to the tracked head.
        V f = front(g.yaw), r = right(g.yaw), origin = g.cam + f * 3.8f;
        float spread = Journey::ramp((t - .09f) / .92f);
        float fold = (1 - spread) * 1.26f;
        V pivot = origin + up * (.13f - .095f * (1 - spread));
        Art wings;
        for (int sign : {-1, 1})
        {
            // Two rigid panels with their inner edges on the same vertical hinge.
            V half = (r * std::cos(fold) + f * (sign * std::sin(fold))) * .4675f;
            size_t start = wings.vertices.size();
            wings.quad(pivot + half * sign, half, up * .3825f, 0, 1);
            for (size_t i = start; i < wings.vertices.size(); i++)
                wings.vertices[i].u = wings.vertices[i].u * .5f + (sign > 0 ? .5f : 0.f);
        }
        glBindTexture(GL_TEXTURE_2D, crest);
        drawArt(wings, 26);
        Art title;
        title.quad(origin - up * (.66f + .07f * (1 - Journey::ramp((t - .42f) / .74f))), r * 1.18f,
                   up * .354f, 0, 1);
        glBindTexture(GL_TEXTURE_2D, wordmark);
        drawArt(title, 27);

        Art sparks;
        for (int i = 0; i < 64; ++i)
        {
            float seed = i * 2.39996f, phase = t * (.56f + .17f * std::sin(seed)) + seed;
            float drift = std::sin(seed * 3.1f + t * .37f);
            float x = (.46f + 3.1f * std::abs(std::sin(seed))) * (i % 2 ? 1 : -1);
            float z = 2.23f * std::sin(seed * 1.37f) + t * .24f - .65f;
            if (std::abs(x) < 1.28f && z < .6f && z > -1.22f)
                continue;
            V center = origin + r * (x + .105f * drift) + up * z + f * (.85f * std::cos(seed * 2.37f));
            float size = .009f + .019f * (.5f + .5f * std::sin(phase * 4));
            sparks.quad(center, r * size, up * size * 1.55f, 0, 1);
        }
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        drawArt(sparks, 28);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    void eye(const Journey &g, V pos, V side, V top, V look, const XrFovf &fov,
             const Opening &intro = Opening{Opening::duration})
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glClearColor(.62, .76, .86, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(program);
        if (!g.world.inside)
            reflectRiver(g, side, top, look, fov);
        else
            glUniform1i(locRiverPass, 0);
        glBindVertexArray(vao);
        glUniform3fv(locEye, 1, &pos.x);
        glUniform3fv(locViewOrigin, 1, &g.cam.x);
        glUniform3fv(locSide, 1, &side.x);
        glUniform3fv(locTop, 1, &top.x);
        glUniform3fv(locForward, 1, &look.x);
        glUniform1f(locTime, g.time);
        float left = tanf(fov.angleLeft), rightEdge = tanf(fov.angleRight), bottom = tanf(fov.angleDown),
              upper = tanf(fov.angleUp);
        glUniform4f(locFrustum, left, rightEdge, bottom, upper);
        std::array<V, 5> planes{look, side - look * left, look * rightEdge - side, top - look * bottom,
                                look * upper - top};
        submitted = 0;
        if (!g.world.inside)
            drawTerrain(g, pos, planes);
        if (!g.world.inside)
            for (const auto &b : batches)
            {
                if ((b.range > 0 && (g.cam - b.center).len() > b.range) || !b.visible(pos, planes))
                    continue;
                submitted += b.count / 3;
                glUniform1i(locMode, b.mode);
                glUniform3fv(locTint, 1, &b.color.x);
                if (b.mode == 3 || b.mode == 14 || b.mode == 15)
                {
                    glActiveTexture(GL_TEXTURE1);
                    glBindTexture(GL_TEXTURE_2D, b.detail);
                    if (b.arm)
                    {
                        glActiveTexture(GL_TEXTURE12);
                        glBindTexture(GL_TEXTURE_2D, b.arm);
                    }
                    glActiveTexture(GL_TEXTURE0);
                }
                glBindTexture(GL_TEXTURE_2D, b.tex);
                glBindVertexArray(b.vao);
                glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, nullptr);
            }
        showTraveller(g);
        drawArt(figure, 4);
        drawArt(shine, 7);
        glBindVertexArray(skyVao);
        glUniform1i(locMode, g.world.inside ? 33 : 5);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        drawArt(shadow, 8);
        if (!flames.vertices.empty())
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            drawArt(flames, 24);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        glDisable(GL_DEPTH_TEST);
        if (intro.active())
        {
            dawn(g, intro);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            return;
        }
#if !defined(__ANDROID__) && defined(RIVERLIGHTS_PREVIEW)
        if (std::getenv("RIVERLIGHTS_CATALOG"))
        {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            return;
        }
#endif
        // One common world-space focal plane for both eyes. Head movement never steers the avatar.
        V f = front(g.yaw), r = right(g.yaw), o = g.cam + f * 2.55f - up * 1.77f;
        auto hud = AtlasArt::book(g);
        drawArt(hud.plates, 34);
        glBindTexture(GL_TEXTURE_2D, journal);
        drawArt(hud.letters, 35);
        if (!g.world.map && !g.world.inside && (g.player - points[0]).flat().len() < 154)
        {
            Art marks;
            for (int i = 0; i < 3; i++)
                marks.gem(o + r * ((i - 1) * .054f) + up * .11f, .023f,
                          g.trial.IsLit(static_cast<Site>(i)) ? aqua : gold);
            if (g.resting || g.warmth > 0)
            {
                float filled = g.resting ? g.restTime * .5f : g.warmth / 60.f;
                V start = o + up * .157f - r * .19f;
                marks.bar(start, start + r * .38f, .008f, .008f, slate, 5);
                marks.bar(start + up * .004f, start + up * .004f + r * (.38f * filled), .009f, .009f,
                          {1, .49f, .095f}, 5);
            }
            for (int i = 0; i < std::min(10, g.apples); ++i)
                marks.gem(o + r * (.16f + .027f * i) + up * .11f, .017f, {1, .19f, .06f});
            drawArt(marks, 7);
        }
        if (g.world.transition > 0)
        {
            glUniform2f(locDawn, 0, Journey::ramp(g.world.transition / .38f));
            glBindVertexArray(skyVao);
            glUniform1i(locMode, 25);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
};
} // namespace valley
