// Included within Draw. Near trees are built from one trunk, tapered limbs,
// oriented crown clusters and leaf sprays. Keep these in one draw per grove.
// A single atlas supplies the different species, leaf edges and bark.
struct CrownMesh
{
    std::vector<Vertex> v;
    std::vector<GLuint> ids;
    void limb(V a, V b, float r, float tip, int sides)
    {
        V axis = (b-a).unit();
        V U = axis.cross({.61f,.79f,0}).unit(), W = axis.cross(U);
        GLuint first = v.size();
        for (int i = 0; i <= sides; ++i)
        {
            float f = float(i)/sides;
            V normal = U*std::cos(2*pi*f) + W*std::sin(2*pi*f);
            float tex = .506f + .488f*f;
            v.push_back({a+normal*r, normal, tex, .506f, {.76f,.70f,.60f}});
            v.push_back({b+normal*tip, normal, tex, .988f, {.99f,.92f,.81f}});
            if (i)
            {
                GLuint j = first + (i-1)*2;
                ids.insert(ids.end(), {j,j+1,j+2,j+1,j+3,j+2});
            }
        }
    }
    void spray(V center, V edge, V half, V normal, V color, float u, float width, float y, float height)
    {
        GLuint k = v.size();
        V bottom = center - half, top = center + half;
        v.push_back({bottom-edge,normal,u,y+height,color*.78f});
        v.push_back({bottom+edge,normal,u+width,y+height,color*.81f});
        v.push_back({top+edge*.90f,normal,u+width,y,color*1.08f});
        v.push_back({top-edge*.90f,normal,u,y,color});
        ids.insert(ids.end(), {k,k+1,k+2,k,k+2,k+3});
    }
    void tree(const Tree &t)
    {
        const bool pine = t.kind < 2;
        V b = t.base;
        float h = t.h, r = t.r, spin = 6.28f*t.shade + .21f*b.x;
        float bark = h * (pine ? .024f : .033f);
        V fork = b + up*(h*.29f) + front(spin)*bark*.44f;
        limb(b-up*.34f, fork, bark*1.26f, bark*.79f, 8);
        limb(fork, b+up*(h*(pine ? .95f : .78f)), bark*.81f, .021f, 6);
        for (int j=0; j<4; j++)
        {
            V d = front(spin+j*1.59f);
            V foot = b+d*(bark*2.16f);
            limb(b+up*(bark*1.92f),floorAt(foot.x,foot.y)-up*.07f,bark*.74f,.034f,4);
        }
        const V palette[] = {{.108f,.303f,.195f},{.201f,.375f,.144f},
                             {.331f,.514f,.139f},{.688f,.540f,.144f}};
        int layers = pine ? 17 : 13;
        unsigned seed = hash32(unsigned((b.x+800)*113) ^ unsigned((b.y+450)*611));
        for (int j=0; j<layers; ++j)
        {
            float phase = float(j)/(layers-1);
            float a = spin + j*2.40f + .19f*random01(seed);
            V d = front(a), side = right(a);
            float reach = pine ? .67f-.61f*phase : .51f+.114f*std::sin(phase*4.1f)-.44f*phase*phase;
            float lift = pine ? .31f+.62f*phase : .484f+.354f*phase;
            V tip = b+d*(r*reach) + up*(h*(lift+.042f*random01(seed)));
            V start = fork + ((b + up * (h * .95f)) - fork) * (pine ? phase*.96f : .46f*phase);
            limb(start, tip, bark*(pine ? .20f : .37f), .014f, 3);
            V normal = (d+up*(phase+.45f)).unit();
            float uv = (t.kind+.009f)*.25f;
            V tint = palette[t.kind]*(.67f+.41f*phase+.29f*random01(seed));
            // Crop the crown above the bare stem. Cluster axes follow the branch,
            // giving binocular depth even where the camera looks along a limb.
            if (pine)
            {
                float w = r * (.55f - .37f*phase);
                V slope = (up*.84f-d*.55f) * (h*(.18f-.074f*phase));
                spray(tip-d*(w*.54f), side*w, slope, normal,tint,uv,.245f,.004f,.492f);
                spray(tip-d*(w*.67f),d*w*.72f,up*(slope.z*.89f),normal,tint,uv,.245f,.004f,.492f);
            }
            else
            {
                float w = r * (.418f + .079f * random01(seed));
                float tall = h * (.162f+.056f*random01(seed));
                spray(tip, side*w, (up+d*.23f)*tall,normal,tint,uv,.245f,.004f,.492f);
                spray(tip-d*w*.23f, d*w, (up-side*.28f)*tall,normal,tint,uv,.245f,.004f,.492f);
                spray(tip-up*tall*.44f, (d+up*.4f)*w, (side+up*.34f)*w*.88f,
                      (normal-up*.36f).unit(),tint*.74f,uv,.245f,.004f,.492f);
            }
            // The outer fringe uses the original scanned pine twig and leaf maps.
            for (int k=0; k<(pine ? 4 : 7); ++k)
            {
                float s = (k%2 ? 1.f : -1.f) * (.18f + random01(seed)*.83f);
                V axis = (d+side*s+up*(random01(seed)-.79f)).unit();
                V across = (axis.cross(up)+up*(random01(seed)-.48f)).unit();
                V color = palette[t.kind] * (.80f+.36f*random01(seed)+.13f*phase);
                if (pine)
                {
                    float span = (.098f-.046f*phase)*h;
                    V c = tip + side*(s*.49f*span) - up*(.035f*h);
                    spray(c,across*(span*.39f),axis*(span*.81f),normal,color,.378f,.117f,.506f,.486f);
                }
                else
                {
                    float size = (.023f+.027f*random01(seed))*h;
                    V c = tip + side*(s*r*.29f) + d*(.22f*r) + up*((random01(seed)-.6f)*.29f*h);
                    spray(c,across*(size*.44f),axis*size,normal,color,.004f+.125f*(k%2),.116f,.506f,.472f);
                }
            }
        }
    }
};
