#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DShadow;
in vec3 n,p,colour,shadowCoord;
in vec2 st;
in float dist;
uniform sampler2D tex,detail,skyMap,grassMap,grassN,pathMap,pathN,stone;
uniform sampler2DShadow sunDepth,actorDepth;
uniform sampler2D stoneARM,stoneN,trailARM,surfaceARM,woodland;
uniform vec3 actor,fireCenter,viewOrigin;
uniform vec3 tint,eye;
uniform float clockTime;
uniform vec2 dawn;
uniform int mode,baking,riverPass;
uniform sampler2D riverMap;
uniform vec3 riverOrigin,riverX,riverY,riverDir;
out vec4 frag;
const vec3 sun=vec3(.8037,.2893,.52);
const vec3 horizon=vec3(.859,.895,.913);
const vec3 gold=vec3(1.,.78,.43);
vec3 sky(vec3 r){
    vec2 uv=vec2(.447+atan(r.x,r.y)*.159155,.998-.633*asin(clamp(r.z,0.,1.)));
    vec3 c=texture(skyMap,uv).rgb;
    return mix(horizon,c,smoothstep(.0,.24,r.z))+.125*gold*pow(max(0.,dot(r,sun)),19.);
}
float shadow(){
    if(any(greaterThan(abs(shadowCoord-.5),vec3(.499))))return 1.;
    vec3 t=shadowCoord-vec3(0,0,.00016);
    float value=texture(sunDepth,t);
    if(dist<28.){
        const vec2 span=vec2(.00018,.00013);
        value=.25*(texture(sunDepth,t+vec3(span,0.))+texture(sunDepth,t-vec3(span,0.))+
                   texture(sunDepth,t+vec3(span.y,-span.x,0.))+texture(sunDepth,t+vec3(-span.y,span.x,0.)));
    }
    return mix(value,1.,smoothstep(.47,.498,max(abs(t.x-.5),abs(t.y-.5))));
}
float castShadow(){
    vec3 s=p-actor-vec3(0.,0.,.71);
    if(dot(s,s)>59.)return 1.;
    vec3 t=vec3(dot(s,vec3(.3387,-.9409,0.)),dot(s,vec3(.4893,.1761,-.8542)),
                dot(s,-sun))/vec3(2.36,2.36,16.)+.5;
    if(any(greaterThan(abs(t-.5),vec3(.498))))return 1.;
    t.z-=.0012;
    vec2 o=vec2(.0021,.0011);
    return .25*(texture(actorDepth,t+vec3(o,0.))+texture(actorDepth,t-vec3(o,0.))+
                texture(actorDepth,t+vec3(o.y,-o.x,0.))+texture(actorDepth,t+vec3(-o.y,o.x,0.)));
}
vec3 trees(){
    vec2 uv=(p.xy+vec2(512.,128.))*vec2(1.78/2048.,1.5/1536.);
    return texture(woodland,clamp(uv,.001,.999)).rgb;
}
float fifth(float v){float t=v*v;return t*t*v;}
vec3 expose(vec3 c){
    // Shoulder roll-off only above diffuse white. Keep sky and snow detail.
    vec3 h=max(c-.60,0.);
    return sqrt(min(c,vec3(.60))+.40*h/(h+.40));
}
vec3 material(vec3 base,vec3 N,vec3 V,float ao,float rough,float metallic,float lit){
    vec3 albedo=base*base;
    vec3 H=normalize(V+sun);
    float nv=max(.035,dot(N,V)),nl=clamp(dot(N,sun),0.,1.);
    float nh=clamp(dot(N,H),0.,1.);
    float r=clamp(rough,.24,.99),a=r*r,a2=a*a;
    float k=(r+1.)*(r+1.)*.125;
    vec3 f0=mix(vec3(.038),albedo,metallic);
    vec3 F=f0+(1.-f0)*fifth(1.-clamp(dot(H,V),0.,1.));
    // GGX normal distribution, Schlick-Smith visibility. Sun strength includes 1/pi.
    float den=nh*nh*(a2-1.)+1.;
    float dg=a2/max(.00012,4.*den*den*mix(nv,1.,k)*mix(nl,1.,k));
    vec3 diffuse=albedo*(1.-metallic)*(1.-F);
    vec3 direct=(diffuse+F*dg)*nl*vec3(1.70,1.46,1.13)*lit;
    vec3 ambient=mix(vec3(.18,.135,.084),vec3(.326,.438,.591),N.z*.5+.5);
    vec3 R=reflect(-V,N);
    vec3 environment=mix(vec3(.136,.143,.085),vec3(.39,.60,.88),smoothstep(-.18,.67,R.z));
    if(metallic>.35 || (dist<14. && rough<.54)){
        vec2 uv=vec2(.447+atan(R.x,R.y)*.159155,.998-.633*asin(clamp(R.z,0.,1.)));
        vec3 skyColor=textureLod(skyMap,uv,3.+r*5.).rgb;
        environment=mix(environment,skyColor*skyColor,smoothstep(.01,.32,R.z));
    }
    vec3 specular=environment*(f0+(max(vec3(1.-r),f0)-f0)*fifth(1.-min(1.,nv)))*(1.-.8*a);
    return expose(max(vec3(0.),direct+(ambient*diffuse+specular)*ao));
}
vec3 bumped(vec3 N,vec2 uv,float strength){
    vec3 a=dFdx(p),b=dFdy(p);
    vec2 du=dFdx(uv),dv=dFdy(uv);
    vec3 T=cross(b,N)*du.x+cross(N,a)*dv.x;
    vec3 B=cross(b,N)*du.y+cross(N,a)*dv.y;
    float scale=inversesqrt(max(max(dot(T,T),dot(B,B)),1.e-14));
    vec2 offset=texture(detail,uv).rg*2.-1.;
    return normalize(N+strength*scale*(offset.x*T-offset.y*B));
}
// The mirrored view uses a cheaper diffuse pass. Clip the submerged land
// before it can cover the opposite bank, and retain silhouettes through foliage.
vec3 bankColor(vec3 N) {
    if(p.z < -1.85 + .7*sin(p.y*.007) - .01)discard;
    vec3 c=tint;
    if(mode==9){
        c=vec3(.30,.46,.19)*(.67+.6*texture(tex,st).g);
    }else if(mode==18 || mode==30){
        c=mix(vec3(.24,.34,.33),vec3(.93,.97,1.),smoothstep(76.,110.,p.z+N.z*18.));
    }else if(mode==13){
        c=texture(tex,p.xz*.27).rgb;
    }else if(mode==11){
        c=mix(vec3(.08,.22,.16),vec3(.27,.405,.19),st.x);
    }else if(mode==20 || mode==31 || mode==2 || mode==1 || mode==14 || mode==15){
        vec4 sampleColor=texture(tex,st);
        if(sampleColor.a<.40)discard;
        c=sampleColor.rgb;
        if(mode==20 || mode==2)N=vec3(0.,0.,1.);
    }
    c*=vec3(.48,.57,.65)+max(0.,dot(N,sun))*vec3(.88,.78,.6);
    return mix(c,vec3(.58,.76,.88),1.-exp(-dist*.0025));
}

vec3 current(vec3 V) {
    float t=clockTime;
    float bend=64.+19.*sin(p.y*.019)+10.*sin(p.y*.043+.3);
    vec2 reach=vec2(p.x-bend,p.y);
    vec2 atlas=vec2(.5+reach.x/32.,(p.y+96.)/448.);
    vec3 bed=texture(detail,clamp(atlas,vec2(.002,.0004),vec2(.998,.9996))).rgb;
    float mapped=smoothstep(-96.,-92.,p.y)*(1.-smoothstep(348.,352.,p.y));
    bed=mix(vec3(.79*(1.-smoothstep(6.,14.,abs(reach.x))),1.,1.),bed,mapped);
    float depth=1.8*bed.r;
    float edge=bed.g*2.;
    float rock=1.-smoothstep(.0,.9,bed.b*2.);
    float nearView=1.-smoothstep(11.,54.,dist);
    float shoreView=smoothstep(.03,.36,depth);

    // Long wave trains follow the river. Short waves run across the wind.
    // Phase uses world metres so it is locked to the scene for both eyes.
    vec2 a=texture(tex,(reach-vec2(.036,.36)*t)*vec2(.062,.086)).rg-.5;
    vec2 b=texture(tex,(p.yx+vec2(-.17,.041)*t)*vec2(.13,.18)+a*.037).gr-.5;
    vec2 ripple=texture(tex,(reach+vec2(.04,-.25)*t)*vec2(.36,.44)).rg-.5;
    vec2 flow=a*1.14+b*.73+ripple*(.19+.26*rock)*nearView;
    vec2 tilt=flow*(.091+.091*nearView+.095*rock);
    vec3 wave=normalize(vec3(tilt,1.));
    vec3 R=reflect(-V,wave);
    float nv=clamp(dot(V,wave),0.,1.);
    float light=shadow();
    if(dist<12.)light*=castShadow();

    // Offset the bottom along the refracted ray. Extinction travels further
    // through green and blue than red, exposing warm gravel in the shallows.
    vec2 floorUV=p.xy+refract(-V,wave,.751).xy*depth*1.18-flow*depth*.22;
    vec3 gravel=texture(stone,floorUV*.83).rgb;
    float sand=texture(pathMap,floorUV*.23).r;
    vec3 bottom=mix(vec3(.49,.407,.267),vec3(.88,.81,.595),sand)*(.34+1.58*gravel);
    float minerals=texture(stone,floorUV*.054).g;
    vec2 lightUV=floorUV*.225+vec2(sand,minerals)*.18;
    float net=texture(tex,lightUV+vec2(.016,-.034)*t+a*.096).b;
    float lens=texture(tex,lightUV.yx*.83+vec2(-.04,.023)*t+b*.072).b;
    float rays=(net*.55+lens*.35+net*lens*2.3)*smoothstep(.02,.29,depth);
    bottom+=vec3(.59,.91,.74)*rays*nearView*light*mix(.29,.91,smoothstep(.16,.56,minerals));
    float path=depth*mix(1.69,1.19,nv)*(.92+.26*sand);
    vec3 transmission=exp(-path*vec3(3.45,1.76,1.31));
    vec3 volume=mix(vec3(.047,.638,.633),vec3(.025,.314,.417),smoothstep(.28,1.13,depth+.26*(minerals-.4)));
    vec3 water=mix(volume,bottom,transmission);
    water*=mix(vec3(.36,.55,.67),vec3(1.02,1.04,1.),light);
    water*=.77+.23*smoothstep(.0,.32,edge);

    vec3 reflected=sky(R);
    if(riverPass==1){
        // Sample a virtual point behind the water. Reprojection includes the
        // per-eye baseline. Distortion fades near the contact with the shore.
        vec3 q=p-riverOrigin;
        q.xy-=(eye.xy-riverOrigin.xy)*clamp(14./(dist+14.),0.,1.);
        float w=dot(q,riverDir);
        vec2 uv=.5+vec2(dot(q,riverX),dot(q,riverY))/max(w,.001);
        vec3 perturb=R-vec3(-V.xy,V.z);
        uv+=vec2(dot(perturb,riverX),dot(perturb,riverY))*
            (.44+.24*nearView)*smoothstep(.0,1.45,edge)*shoreView;
        float border=max(abs(uv.x-.5),abs(uv.y-.5));
        float fade=(1.-smoothstep(.41,.50,border))*step(.01,w)*(1.-smoothstep(59.,97.,dist));
        // A perturbed ray below the reflected horizon would sample a hole
        // under the bank. Fade those rays into deep water, never bright sky.
        vec3 bank=texture(riverMap,clamp(uv,.002,.998)).rgb;
        bank=mix(water,bank,smoothstep(-.015,.072,R.z));
        reflected=mix(reflected,bank,fade);
    }
    float fresnel=(.075+.86*pow(1.-nv,2.8))*mix(.19,1.,smoothstep(.0,.45,edge));
    vec3 c=mix(water,reflected*vec3(.82,.96,1.06),fresnel);
    // Wakes break around boulders. Broad fading at distance avoids hot pixels.
    float strand=edge+.14*flow.y+.05*sin(t*2.4+reach.y*4.+reach.x*3.);
    float width=.145+.28*rock;
    float suds=(1.-smoothstep(.0,width,strand))*(.45+.78*net+.67*lens);
    suds+=rock*(1.-smoothstep(.0,.15,abs(strand-.36+.06*sin(t*2.))))*rays;
    c=mix(c,vec3(.82,.98,.96)*(.63+.37*light),clamp(suds,0.,1.)*(.46+.48*rock)*nearView);
    float sunDot=clamp(dot(sun,R),0.,1.);
    float gleam=(.115*pow(sunDot,48.)+.39*pow(sunDot,395.))*smoothstep(.0,.12,depth);
    c+=vec3(1.,.914,.70)*gleam*light;
    return mix(c,horizon,1.-exp(-dist*.0015));
}
vec3 fireLight(vec3 N){
    vec3 d=fireCenter-p;
    float d2=dot(d,d);
    float power=(.73+.07*sin(clockTime*6.)+.036*sin(clockTime*9.4))*max(0.,1.-.127*d2);
    return vec3(1.,.365,.049)*power*(.18+.82*max(0.,dot(N,d)*inversesqrt(.01+d2)))/(.71+d2);
}
// A single, time-independent display transform for both views. The reflected
// scene is still ungraded when sampled by current(). Leave text and UI colours alone.
vec3 valleyColor(vec3 c,float strength){
    c=max(c,vec3(0.));
    float y=dot(c,vec3(.2126,.7152,.0722));
    float chroma=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
    // Keep colour in stone and shadow, ease highly saturated foliage and sky.
    float lift=(.146-.199*smoothstep(.12,.61,chroma))*strength;
    lift-=.052*smoothstep(.04,.33,c.g-max(c.r,c.b));
    c+=lift*(c-y);
    float light=smoothstep(.15,.88,y);
    c*=mix(vec3(1.016,1.,.989),vec3(1.026,.988,.932),light);
    c+=vec3(.009,.007,.006)*(1.-smoothstep(.06,.46,y));
    // Smooth shoulder above diffuse white. Scale RGB together to retain hue,
    // including bright surfaces whose unbounded albedo exceeds 1.
    float peak=max(c.r,max(c.g,c.b));
    float knee=.751-.094*light;
    float excess=max(0.,peak-knee);
    float limit=.31-.031*light;
    float loss=excess*excess/(limit+excess);
    return c*(1.-loss/max(peak,.0001));
}
void sunrise(){
    float t=dawn.x;
    float show=dawn.y*(1.-smoothstep(1.99,2.82,t));
    if(mode==25){
        vec3 ray=normalize(p);
        float center=max(0.,ray.y+.024*ray.z);
        float shine=pow(center,18.);
        float rim=pow(center,4.);
        vec3 tint=mix(vec3(.009,.035,.088),vec3(.011,.182,.216),rim);
        tint+=vec3(.027,.105,.098)*shine;
        tint+=vec3(.28,.126,.012)*pow(center,89.)*smoothstep(.15,.91,t)*(1.-smoothstep(1.,1.84,t));
        float fade=1.-smoothstep(1.28+.85*(1.-rim),3.2,t);
        frag=vec4(tint*(.56+.44*smoothstep(0.,.72,t)),dawn.y*fade*(1.-.07*smoothstep(.2,1.87,t)));
    }else if(mode==28){
        vec2 d=abs(2.*st-1.);
        float light=1.-smoothstep(.0,.98,sqrt(d.x)+sqrt(d.y));
        frag=vec4(1.,.72,.26,show*smoothstep(.0,.78,t)*light*.61);
    }else{
        vec4 ink=texture(tex,st);
        float phase=mode==26 ? smoothstep(.0,.36,t) : smoothstep(.54,1.21,t);
        float glint=1.-smoothstep(.0,.23,abs(st.x+.133*st.y-1.19*(t-.985)));
        frag=vec4(ink.rgb*.94+vec3(.11,.10,.08)*glint*(1.-.82*ink.rgb),ink.a*show*phase);
    }
}
void main(){
    if(baking>0){
        if((mode==2||mode==20||mode==22) && texture(tex,st).a<.425)discard;
        frag=vec4(1.);return;
    }
    if(mode>=25 && mode<=28){sunrise();return;}
    if(mode==34){frag=vec4(colour,.934);return;}
    if(mode==35){float a=texture(tex,st,-.43).r;frag=vec4(colour,smoothstep(.15,.86,a));return;}
    if(mode==33){
        vec3 ray=normalize(p);
        float cloud=texture(skyMap,vec2(.447+atan(ray.x,ray.y)*.159155,.69-.25*ray.z)).r;
        vec3 night=mix(vec3(.017,.025,.089),vec3(.095,.445,.54),exp(-abs(ray.z+.12)*3.6));
        night+=vec3(.06,.07,.155)*cloud;
        float s=fract(sin(dot(floor(ray*391.),vec3(7.11,31.7,21.4)))*4134.1);
        frag=vec4(night+vec3(.56,.63,.63)*smoothstep(.9987,.9999,s),1.);return;
    }
    if(mode==30){
        if(p.x> -159.96 && p.x<223.96 && p.y> -95.96 && p.y<351.96)discard;
        vec3 N=normalize(n);
        if(riverPass==2){frag=vec4(bankColor(N),1.);return;}
        vec3 stoneBase=texture(stone,p.xy*.123+p.z*.047).rgb;
        vec3 moss=texture(grassMap,p.xy*.238).rgb;
        float warm=1.-smoothstep(-87.,125.,p.y);
        vec3 ground=moss*mix(vec3(.78,.96,.76),vec3(1.46,1.,.57),warm);
        float snow=smoothstep(79.,112.,p.z+23.*(stoneBase.g-.5))*smoothstep(.44,.91,N.z);
        if(p.y>352.){
            vec2 s=texture(tex,st).xy*2.-1.;
            N=normalize(mix(N,vec3(s,sqrt(max(.01,1.-dot(s,s)))),.74*smoothstep(360.,493.,p.y)));
            float grit=texture(stone,vec2(.087*p.x+.032*p.y,.155*p.z+.027*p.y)).r;
            snow=smoothstep(81.,108.,p.z+24.*(grit-.5))*smoothstep(.39,.76,N.z+.33*(grit-.42));
            stoneBase*=.72+.74*grit;
        }
        vec3 c=mix(ground,stoneBase*vec3(.82,.89,1.02),smoothstep(.13,.47,1.-N.z+.28*stoneBase.r));
        float nearBorder=min(min(abs(p.x+160.),abs(p.x-224.)),min(abs(p.y+96.),abs(p.y-352.)));
        float local=smoothstep(-185.,-156.,p.x)*(1.-smoothstep(220.,255.,p.x))*smoothstep(-127.,-88.,p.y)*(1.-smoothstep(345.,384.,p.y));
        c=mix(c,moss*vec3(.89,.93,.83),local*(1.-smoothstep(1.,25.,nearBorder))*.77);
        float strata=.66+.86*texture(stone,vec2(.093*p.x+.026*p.y,.196*p.z+.028*p.y)).g;
        c*=mix(1.,strata,smoothstep(45.,91.,p.z));
        c=mix(c,vec3(.887,.927,.977)*(.80+.36*stoneBase.g),snow);
        vec3 wood=trees();c*=1.-.37*wood.r-.19*wood.g;
        c*=vec3(.47,.62,.81)+vec3(.85,.73,.46)*max(0.,dot(sun,N));
        if(dist<11.)c*=.57+.43*castShadow();
        vec3 air=mix(vec3(.386,.563,.68),vec3(.749,.822,.88),smoothstep(180.,770.,dist));
        frag=vec4(valleyColor(mix(c,air,(1.-exp(-dist*.00135))*(1.-.34*snow)),.86),1.);return;
    }
    // Keep the third-person view open in dense forest. Use the shared centre
    // of the two views so a leaf never disappears in just one eye.
    if((mode==31 || mode==32 || mode==36) && riverPass!=2){
        vec3 toActor=actor+vec3(0.,0.,.86)-viewOrigin;
        vec3 offset=p-viewOrigin;
        float u=clamp(dot(offset,toActor)/max(.01,dot(toActor,toActor)),0.,1.);
        if(length(offset-u*toActor)<mix(1.24,.53,u) && (mode!=32 || p.z>actor.z+.38))discard;
    }
    if(mode==36){
        vec3 N=normalize(n);
        float facing=dot(N,sun);
        vec3 c;
        vec4 leaf=texture(tex,st);
        if(leaf.a<.39)discard;
        if(st.x>.5 && st.y>.5){
            c=colour*(.051+1.34*leaf.rgb)*vec3(1.15,1.02,.92);
            c*=vec3(.46,.56,.67)+vec3(.83,.72,.44)*max(0.,facing);
        }else{
            float variation=st.y<.5 ? .065+1.37*leaf.g : .44+1.56*leaf.g;
            vec3 base=vec3(variation);
            float light=clamp(.48+.50*facing,0.,1.);
            float veins=smoothstep(.05,.48,leaf.g);
            light*=.79+.21*veins;
            float rim=max(0.,dot(normalize(p-viewOrigin),sun));
            c=colour*base*mix(vec3(.48,.62,.71),vec3(1.20,1.09,.77),light);
            c+=vec3(.080,.075,.027)*rim*rim*light;
        }
        if(riverPass==2 && p.z< -1.85+.7*sin(p.y*.007))discard;
        frag=vec4(riverPass==2 ? c : valleyColor(c, .88),1.);
        return;
    }
    if(mode==31){
        if(riverPass==2){frag=vec4(bankColor(n),1.);return;}
        vec4 leaf=texture(tex,st,.16);if(leaf.a<.405)discard;
        vec3 light=mix(vec3(.43,.59,.64),vec3(1.23,1.13,.79),(.42+.50*abs(dot(sun,n)))*shadow());
        frag=vec4(valleyColor(leaf.rgb*light*(1.12-.39*st.y),1.),1.);return;
    }
    if(mode==32){
        float light=.29+.71*max(0.,dot(n,sun));
        float cover=shadow();
        if(dist<9.)cover*=castShadow();
        float rib=1.-smoothstep(.01,.18,abs(st.x-.5));
        vec3 c=colour*(vec3(.48,.64,.75)+vec3(.97,.80,.50)*light*cover);
        float sharp=1.-smoothstep(2.,7.,dist);
        c*=1.+sharp*(.18*rib-.09*smoothstep(.05,.42,abs(st.x-.5)));
        c*=1.-.25*trees().g;
        c+=vec3(.053,.047,.008)*cover*min(1.,st.y*3.);
        frag=vec4(valleyColor(c,.72),1.);return;
    }
    if(mode==24){
        float f=(1.-smoothstep(.08,1.,abs(st.x)))*(1.-smoothstep(.11,.99,st.y));
        frag=vec4(mix(vec3(1.,.127,.006),vec3(1.,.73,.195),f*f),f*.62);return;
    }
    if(mode==5){
        vec3 cloud=sky(normalize(p));
        frag=vec4(riverPass==2 ? cloud : valleyColor(cloud,1.16),1.);return;
    }
    if(mode==6){frag=texture(tex,st);return;}
    if(mode==7){frag=vec4(colour*(.856+.113*abs(n.z)),1.);return;}
    if(mode==8){frag=vec4(.027,.044,.043,.61*max(0.,1.-dot(st,st)));return;}
    vec3 N=normalize(n);
    if(mode==10 && distance(p.xy,fireCenter.xy)<.85) discard;
    if((mode==2 || mode==11 || mode==20) && dist<1.45 && actor.z>5.) discard;
    if(mode==22 && (texture(tex,st).a<.38 || dist<1.28))discard;
    if(riverPass==2 && mode>=21){frag=vec4(colour,1.);return;}
    if(riverPass==2){frag=vec4(bankColor(N),1.);return;}
    vec3 V=normalize(eye-p);
    vec3 c=tint;
    float fill=1.,rough=.79,ao=1.,metal=0.,canopy=1.;
    if(mode==19){
        bool face=st.x>-.5;
        c=colour;
        if(face){
            c=texture(tex,st).rgb;
            N=bumped(N,st,.58);
            if(c.b>c.r+.025 && c.b>.49 && c.g>.44){
                float strand=smoothstep(.32,.92,c.r*.7+c.g*.3);
                c=mix(vec3(.28,.079,.054),vec3(1.,.603,.257),strand);
            }
        }
        if(!face){
            float weave=texture(surfaceARM,vec2(-st.x-1.,st.y),-.31).r;
            float thread=smoothstep(.49,.68,weave);
            c*=.82+.39*weave;
            if(c.g>c.r*1.45||st.y>=30.)c=mix(c,vec3(.99,.77,.346),thread*.66);
            float stitch=sin(st.x*213.)*sin(st.y*162.);
            float fine=1.-smoothstep(.004,.046,max(fwidth(st.x),fwidth(st.y)));
            c*=1.+fine*.08*stitch;
            if(c.r>c.b*1.6 && c.g>.45)c+=gold*.25*pow(max(0.,dot(N,normalize(V+sun))),13.);
            if(st.y>=30.&&st.y<32.)c*=1.+.15*cos(28.*st.x+st.y)*fine;
        }
        float key=clamp(.22+.78*dot(N,normalize(vec3(-.46,-.44,.82))),0.,1.);
        float edge=pow(1.-clamp(abs(dot(N,V)),0.,1.),3.);
        vec3 sunlight=vec3(1.,.89,.66)*max(0.,dot(N,sun))*shadow();
        float sheen=pow(max(0.,dot(N,normalize(V+sun))),18.);
        c*=vec3(.66,.69,.77)+vec3(.38,.36,.30)*smoothstep(.09,.72,key)+sunlight*.24;
        c+=edge*vec3(.12,.19,.225)+(.09*sheen)*gold;
        c+=fireLight(N)*(.29+c*.57);
        frag=vec4(valleyColor(c,.67),1.);return;
    }
    if(mode==20){
        vec4 leaf=texture(tex,st,.32);
        if(leaf.a<.405)discard;
        float u=fract(st.x*4.)*2.-1.;
        vec3 crown=normalize(vec3(n.yz*u,.51-st.y)+.44*V);
        float key=.52+.44*dot(crown,sun);
        vec3 color=leaf.rgb*mix(vec3(.67,.84,.91),vec3(1.04,.97,.78),n.x);
        color*=mix(vec3(.42,.53,.7),vec3(1.17,1.09,.89),key*(.76+.24*shadow()))*(1.10-.39*st.y);
        color=mix(color,vec3(.29,.38,.21),.09);
        float mist=1.-exp(-max(0.,dist-11.)*.00198);
        vec3 air=mix(vec3(.278,.447,.54),vec3(.545,.676,.791),smoothstep(170.,735.,dist));
        frag=vec4(valleyColor(mix(color,air,mist),1.04),1.);return;
    }
    if(mode==1||mode==2||mode==14){
        vec4 base=texture(tex,st);
        c=base.rgb;
        if(mode==2){
            if(base.a<.39)discard;
            N=normalize(vec3(.56*N.xy,abs(N.z)*.53+.56));
            c*=vec3(1.21,1.43,1.15);
        }
        if(mode==14){
            N=bumped(N,st,.93);
            vec3 arm=texture(surfaceARM,st).rgb;
            ao=.26+.74*arm.r;
            rough=arm.g*.91;
            metal=arm.b;
            if(p.z<.1){
                float wet=1.-smoothstep(.02,.29,p.z+1.85-.7*sin(p.y*.007)+.09*(c.r-.42));
                c*=1.-.34*wet;
                rough=mix(rough,.32,wet);
            }
        }
    }else if(mode==9){
        float river=64.+19.*sin(p.y*.019)+10.*sin(p.y*.043+.3);
        float track=river-42.+.09*(p.y-158.);
        vec3 macro=texture(tex,st).rgb;
        vec2 uv=p.xy*.285;
        vec3 grass=texture(grassMap,uv).rgb;
        vec3 dirt=texture(pathMap,p.xy*.25).rgb;
        float m=texture(stone,p.xy*.043).g;
        float edge=abs(p.x-track)+.21*sin(2.5*p.y)+1.3*(grass.r-.41)+.7*(m-.4);
        float path=(1.-smoothstep(.83,1.85,edge))*smoothstep(139.,151.,p.y)*(1.-smoothstep(256.,265.,p.y));
        vec3 green=grass*vec3(.82,.97,.95)+vec3(.0,.026,.049);
        green*=.54+macro.g*.79+.48*(m-.36);
        float shade=sin(.143*p.x+.081*p.y)+.57*cos(.25*p.y-.18*p.x)+.66*sin(.32*p.x);
        green*=mix(vec3(.71,.83,.96),vec3(1.12,1.04,.89),smoothstep(-1.25,1.,shade));
        green=mix(green,green*vec3(1.31,1.07,.82),smoothstep(.37,.67,macro.r));
        float rock=smoothstep(.14,.34,1.-N.z+.35*(m-.35))*(1.-path);
        c=mix(green,dirt*vec3(1.02,.985,.94),path);
        c=mix(c,texture(stone,p.xy*.13).rgb*vec3(1.03,1.07,1.12),rock);
        vec2 surface=mix(texture(grassN,uv).rg,texture(pathN,p.xy*.25).rg,path)*2.-1.;
        vec3 cover=trees();
        canopy=1.-max(cover.r*.94,cover.g*.80);
        vec2 pathProps=texture(trailARM,p.xy*.25).rg;
        vec2 stoneProps=texture(stoneARM,p.xy*.13).rg;
        ao=mix(mix(.96,pathProps.r,path),stoneProps.r,rock)*(1.-.63*cover.r-.32*cover.b);
        rough=mix(mix(.9,pathProps.g*.76,path),stoneProps.g,rock);
        c*=mix(vec3(1.),vec3(.66,.84,.73),cover.b);
        vec2 stoneSlope=texture(stoneN,p.xy*.13).rg*2.-1.;
        surface=mix(surface,stoneSlope,rock);
        if(abs(p.x-river)<18. && p.z<.5){
            float dry=p.z+1.85-.7*sin(p.y*.007);
            vec3 pebbles=texture(stone,p.xy*.83).rgb;
            float shore=1.-smoothstep(.06,.42,dry+.59*(grass.r-.35)+.63*(pebbles.r-.45)+.38*(m-.39));
            vec3 gravel=mix(vec3(.49,.407,.267),vec3(.88,.81,.595),dirt.r)*(.34+1.58*pebbles);
            float wet=1.-smoothstep(.01,.21,dry);
            c=mix(c,gravel*(.92-.21*wet),shore);
            rough=mix(rough,.81-.29*wet,shore);
            surface=mix(surface,texture(stoneN,p.xy*.83).rg*2.-1.,shore);
        }
        N=normalize(N+vec3(surface*vec2(.70,-.70),0.)*(1.-smoothstep(17.,71.,dist)));
    }else if(mode==3){
        frag=vec4(valleyColor(current(V),.48),1.);return;
    }else if(mode==21){
        vec2 uv=vec2((p.x+p.y)*1.8,p.z*.48);
        c=colour*(.26+texture(tex,uv).rgb*1.77);
        rough=.91;
    }else if(mode==22){
        N=normalize(vec3(N.xy*.52,abs(N.z)*.54+.55));
        c=colour*(.59+1.13*texture(tex,st).g);
        fill=1.12;
    }else if(mode==23){
        if(colour.g>colour.r || (N.z>.78 && N.z<.999)){
            vec3 grass=texture(grassMap,p.xy*.41).rgb;
            vec3 sand=texture(pathMap,p.xy*.43).rgb;
            c=mix(grass,sand,smoothstep(.24,.64,texture(stone,p.xy*.21).g));
        }else{
            c=texture(stone,vec2(.39*(p.x+p.y),p.z*.43)).rgb;
            c*=.65+.63*texture(stone,p.xy*.31).r;
        }
    }else if(mode==4){
        c=colour;rough=.53;metal=(c.r>.64 && c.g>.35 && c.b<.3) ? .56 : 0.;
        float grain=texture(stone,vec2(p.x+p.y,p.z)*1.7).r;
        c*=.92+.20*grain;
        if(c.r>.86 && c.g<.17){ rough=.26; c+=vec3(.12,.016,.009); }
    }else if(mode==10){
        c=mix(vec3(.116,.28,.12),vec3(.53,.69,.225),st.x);
        c=mix(c,vec3(.98,.86,.43),.37*pow(st.y,4.));
        fill=.47+.68*st.y;
    }else if(mode==11){
        c=mix(vec3(.063,.215,.178),vec3(.27,.406,.18),st.x);
        // Crown detail is stationary in world space so the near firs keep their volume in stereo.
        float fringe=texture(stone,p.xy*.47+vec2(.06,p.z*.16)).r;
        float bough=texture(stone,vec2((p.x+p.y)*.36,p.z*.93)).g;
        c=mix(c,vec3(.12,.265,.15),.19);
        c*=.83+.56*bough;
        fill=(.63+.64*st.y)*(.65+fringe*.97);
    }else if(mode==18){
        // The sub-metre relief bake and the indexed highlands share one terrain field.
        vec3 field=texture(tex,clamp(st,vec2(.0007),vec2(.9993))).rgb;
        vec2 slope=field.xy*2.-1.;
        vec3 normalMap=vec3(slope,sqrt(max(.0001,1.-dot(slope,slope))));
        N=normalize(mix(N,normalMap,.83));
        float seams=texture(stone,vec2(p.x*.032+.017*p.y,p.z*.07+p.x*.009)).g;
        float flecks=texture(stone,vec2(p.x*.104,p.y*.061-p.z*.132)).r;
        float pockets=(field.b-.5)*.9;
        float ledges=N.z+.36*(seams-.43)+.17*(flecks-.4)-.24*pockets;
        float height=p.z+seams*24.+flecks*16.-pockets*23.;
        float snow=smoothstep(79.,107.,height)*smoothstep(.40,.76,ledges+.0028*(height-108.));
        float light=clamp(dot(N,sun),0.,1.);
        float strata=texture(stone,vec2(p.x*.071+p.y*.025,p.z*.167+.029*p.x)).r;
        float rockAO=(.73+.42*field.b)*(.76+.44*strata+.16*flecks);
        vec3 shale=mix(vec3(.14,.205,.285),vec3(.61,.57,.52),light)*(.69+.61*seams+.20*flecks);
        vec3 meadow=mix(vec3(.086,.243,.23),vec3(.405,.52,.308),light)*(.72+.63*seams);
        vec3 ice=mix(vec3(.51,.692,.855),vec3(1.09,1.057,.976),smoothstep(.08,.85,light));
        c=mix(shale,meadow,smoothstep(.62,.88,ledges)*(1.-smoothstep(55.,108.,height)));
        c=mix(c*rockAO,ice*(.88+.21*field.b),snow);
        vec3 cover=trees();
        c*=1.-.43*cover.r-.23*cover.g-.32*cover.b;
        c=mix(c,c*vec3(.48,.90,.66),.83*cover.b);
        float blue=1.-exp(-dist*.00095);
        vec3 air=mix(vec3(.40,.64,.80),vec3(.72,.827,.935),smoothstep(295.,940.,dist));
        c=mix(c,air,blue*(1.-.38*smoothstep(67.,163.,p.z)));
        c=mix(c,vec3(.654,.804,.866),.31*(1.-smoothstep(9.,79.,p.z))*smoothstep(170.,385.,dist));
        frag=vec4(valleyColor(c,1.12),1.);return;
    }else if(mode==12){
        float noise=texture(stone,p.xy*.016).g;
        noise=.69*noise+.31*texture(stone,p.xy*.035).r;
        float snow=smoothstep(89.,112.,p.z+noise*49.+(N.z-.55)*46.);
        c=mix(vec3(.225,.29,.356),vec3(.96,.98,1.),snow)*(.57+.95*noise);
        c=mix(vec3(.13,.30,.245),c,smoothstep(15.,62.,p.z+noise*26.));
    }else if(mode==13){
        vec3 weights=N*N;
        vec2 ledge=vec2(p.x*.23+p.y*.13,p.z*.38+p.y*.036);
        vec3 outcrop=texture(tex,p.zy*.27).rgb*weights.x+texture(tex,p.xz*.27).rgb*weights.y+
                     texture(tex,p.xy*.31).rgb*weights.z;
        float strata=texture(stone,ledge).r;
        float cracks=texture(stone,vec2(p.x+p.y,p.z*.39)*.58).g;
        float groove=smoothstep(.013,.058,abs(st.x-.574));
        float occlusion=.54+.32*groove+.28*st.x+.58*st.y;
        c=outcrop*vec3(.96,1.,1.1)*(.64+.68*strata+.27*cracks)*occlusion;
        float turf=smoothstep(.51,.9,N.z+.32*(strata-.44)+.12*cracks);
        c=mix(c,texture(grassMap,p.xy*.18).rgb*vec3(.84,.96,.92)*occlusion,turf*.85);
        vec2 uv=abs(N.z)>.65 ? p.xy*.31 : (abs(N.x)>abs(N.y) ? p.zy:p.xz)*.27;
        vec2 prop=texture(stoneARM,uv).rg;
        ao=prop.r; rough=mix(prop.g,.89,turf);
        vec2 slope=texture(stoneN,uv).rg*2.-1.;
        N=normalize(N+.62*(abs(N.z)>.65 ? vec3(slope,0.) : (abs(N.x)>abs(N.y) ? vec3(0.,slope.yx) : vec3(slope.x,0.,slope.y))));
    }else if(mode==15){
        vec2 uv=(abs(N.z)>.65 ? p.xy : vec2(p.x+p.y,p.z))*.34;
        c=texture(tex,uv).rgb*vec3(1.03,.84,.64);
        N=bumped(N,uv,1.15);
        vec3 arm=texture(surfaceARM,uv).rgb;
        ao=arm.r;rough=arm.g*.76;metal=arm.b;
    }else if(mode==16){
        vec2 uv=vec2(p.x+p.y,p.z);
        c=texture(stone,uv).rgb*vec3(.51,.71,.86);rough=.45;
    }else if(mode==17){
        c=vec3(.82,.47,.168);
        rough=.31;metal=.87;
    }
    float cloud=smoothstep(-1.55,1.05,sin(.058*p.x+.088*p.y+clockTime*.022)+cos(.072*p.x-.04*p.y));
    float lit=min(shadow(),canopy)*mix(.62,1.,cloud);
    if(dist<13.)lit*=castShadow();
    if(mode==4 && dot(N,V)<0.)N=-N;
    if(mode==10 || mode==11 || mode==2 || mode==22){
        float d=dot(N,sun);
        float scatter=.22+.78*max(d,0.)+.18*max(-d,0.);
        c*=fill*(vec3(.44,.58,.66)+scatter*lit*vec3(1.05,.94,.61));
        c+=gold*.07*lit*max(0.,dot(-V,sun));
    }else{
        c=material(c,N,V,ao,rough,metal,lit);
    }
    if(dist<33.)c+=fireLight(N)*(.29+c*.68);
    vec3 fog=mix(vec3(.506,.696,.821),horizon,smoothstep(125.,950.,dist));
    float mist=1.-exp(-max(0.,dist-5.)*.00206);
    if(mode==12)mist=min(.72,mist*.80);
    if(mode==11 && p.y>351.){
        fog=mix(vec3(.29,.50,.607),vec3(.48,.601,.711),smoothstep(180.,565.,dist));
        mist=1.-exp(-dist*.0019);
    }
    frag=vec4(valleyColor(mix(c,fog,mist),1.),1.);
}
