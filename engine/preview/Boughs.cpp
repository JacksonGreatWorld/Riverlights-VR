// Bake a small local atlas for the near canopy. No runtime CPU image processing.
// Top row: two pine and two broadleaf sprays. Bottom: individual foliage and bark.
#include <png.h>
#include <turbojpeg.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>
#include <stdexcept>
#include <vector>

struct Pixel { unsigned char r,g,b,a; };
struct Map
{
    int w, h;
    std::vector<Pixel> data;
    Map(int x,int y):w(x),h(y),data(x*y) {}
    Map(const char *name)
    {
        png_image im{};
        im.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_file(&im,name)) throw std::runtime_error(name);
        im.format=PNG_FORMAT_RGBA;
        w=im.width;
        h=im.height;
        data.resize(w*h);
        if (!png_image_finish_read(&im,nullptr,data.data(),0,nullptr)) throw std::runtime_error(name);
        png_image_free(&im);
    }
    Pixel sample(float x, float y) const
    {
        return data[std::clamp(int(y*h),0,h-1)*w+std::clamp(int(x*w),0,w-1)];
    }
    Pixel &at(int x,int y) {return data[y*w+x];}
};
static unsigned char byte(float v) { return std::clamp(int(v+.5f),0,255); }
int main()
{
    Map leaf("Tree_Leaves.png"), twig("Fir_Twig.png"), out(2048,1024);
    std::ifstream file("Fir_Bark.jpg",std::ios::binary);
    std::vector<unsigned char> raw{std::istreambuf_iterator<char>(file),{}};
    int w,h,sub,cs;
    auto decoder=tjInitDecompress();
    if(tjDecompressHeader3(decoder,raw.data(),raw.size(),&w,&h,&sub,&cs)) return 1;
    Map bark(w,h);
    if(tjDecompress2(decoder,raw.data(),raw.size(),(unsigned char*)bark.data.data(),w,0,h,TJPF_RGBA,0))return 1;
    tjDestroy(decoder);
    for (int y=0;y<512;++y)
        for (int x=0;x<1024;++x)
        {
            out.at(x,512+y) = leaf.sample(x*.8f/1024.f,y*.42f/512.f);
            out.at(1024+x,512+y) = bark.sample(x/1024.f,y/512.f);
            if(x<256)out.at(768+x,512+y) = twig.sample(.015f+.199f*x/256,.020f+.406f*y/512);
        }
    std::mt19937 rng(18746);
    auto rand01 = [&](){return (rng()>>8)*(1.f/16777216.f);};
    for(int kind=0; kind<4; ++kind)
    {
        bool pine=kind<2;
        auto stamp=[&](float X,float Y,float len,float angle,float light,int variant){
            float sn=std::sin(angle),cs=std::cos(angle), width=len*(pine?.47f:.45f);
            for(int y=std::max(5,int(Y-len));y<=std::min(506,int(Y+len));++y)
                for(int x=std::max(5,int(X-len));x<=std::min(506,int(X+len));++x)
                {
                    float dx=x-X,dy=y-Y;
                    float u=.5f+(dx*cs+dy*sn)/width, v=.5f+(-dx*sn+dy*cs)/len;
                    if(u<=0 || v<=0 || u>=1 || v>=1)continue;
                    Pixel p=pine ? twig.sample(.015f+.199f*u,.020f+.406f*v):
                          leaf.sample(.2f*(variant%2)+.006f+.185f*u,.008f+.40f*v);
                    if(p.a<105)continue;
                    const float lightness=light*(.57f+p.g*.0039f)*(.84f+.32f*(1-v));
                    auto l=byte(171*lightness);
                    out.at(kind*512+x,y)={l,l,l,255};
                }
        };
        if(pine)
        {
            // Sweeping secondary shoots diverge from one central axis.
            for(int j=0;j<48;++j)
            {
                float t=j/48.f;
                float span=1.f-.78f*t;
                for(int side:{-1,1})
                {
                    float theta=side*(.41f+.86f*span+.17f*rand01());
                    float len=span*(111+92*rand01());
                    stamp(256+std::sin(theta)*len*.72f,405-312*t-std::cos(theta)*len*.5f,
                          len,theta,.74f+.50f*rand01()+.37f*t,j%3);
                }
                stamp(256+25*(rand01()-.5f),434-383*t,111,.22f*(rand01()-.5f),1.17f,0);
            }
        }
        else
        {
            for(int j=0;j<190;++j)
            {
                float a=rand01()*6.283185f, r=std::sqrt(rand01());
                float X=256+std::sin(a)*r*179, Y=258-std::cos(a)*r*166;
                for(int k=0;k<5;++k)
                {
                    float angle=a+2.1f*(rand01()-.5f);
                    float len=34+53*rand01();
                    stamp(X+len*.30f*std::sin(angle),Y-len*.30f*std::cos(angle),len,angle,
                          .52f+.44f*rand01()+.52f*(1-Y/512)+.16f*r,k%3);
                }
            }
        }
    }
    // Bleed edge colours under the cutout alpha before mip generation.
    for(int pass=0; pass<6; ++pass)
    {
        Map prior=out;
        for(int y=1;y<511;++y)
            for(int x=1;x<2047;++x)
            {
                Pixel &p=out.at(x,y);
                if(p.g || p.a)continue;
                auto l = std::max({prior.at(x-1,y).g,prior.at(x+1,y).g,
                                   prior.at(x,y-1).g,prior.at(x,y+1).g});
                p={l,l,l,0};
            }
    }
    png_image result{};
    result.version=PNG_IMAGE_VERSION;
    result.width=out.w; result.height=out.h; result.format=PNG_FORMAT_RGBA;
    return png_image_write_to_file(&result,"Boughs.png",false,out.data.data(),0,nullptr) ? 0:1;
}
