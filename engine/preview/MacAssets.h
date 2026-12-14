// The host compiler swaps only GLSL's version directive and texture decoding.
Bytes read(const string &path, bool missing = false)
{
    std::ifstream f(*assets / path, std::ios::binary);
    if (!f && !missing)
        throw std::runtime_error(path);
    Bytes v{std::istreambuf_iterator<char>(f), {}};
    if (path == "scene.frag" || path == "scene.vert")
    {
        std::string s(v.begin(), v.end());
        s.replace(0, s.find('\n'), "#version 410 core");
        for (std::string line :
             {"precision highp float;", "precision highp int;", "precision highp sampler2DShadow;"})
        {
            auto p = s.find(line);
            if (p != s.npos)
                s.erase(p, line.size());
        }
        v.assign(s.begin(), s.end());
    }
    return v;
}
GLuint image(const string &name)
{
    if (images.count(name))
        return images.at(name);
    int w, h;
    Bytes pixels;
    auto file = *assets / (name + ".png");
    if (std::filesystem::exists(file))
    {
        png_image im{};
        im.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_file(&im, file.c_str()))
            throw std::runtime_error(name);
        im.format = PNG_FORMAT_RGBA;
        w = im.width;
        h = im.height;
        pixels.resize(PNG_IMAGE_SIZE(im));
        if (!png_image_finish_read(&im, nullptr, pixels.data(), 0, nullptr))
            throw std::runtime_error(name);
        png_image_free(&im);
    }
    else
    {
        auto data = read(name + ".jpg", true);
        if (data.empty())
            return 0;
        auto decoder = tjInitDecompress();
        int subsamp, space;
        if (tjDecompressHeader3(decoder, data.data(), data.size(), &w, &h, &subsamp, &space))
            throw std::runtime_error(name);
        pixels.resize(w * h * 4);
        if (tjDecompress2(decoder, data.data(), data.size(), pixels.data(), w, 0, h, TJPF_RGBA, 0))
            throw std::runtime_error(name);
        tjDestroy(decoder);
    }
    return upload(name, w, h, pixels);
}
