#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 dye;
layout(location=4) in float joint;
uniform mat4 rig[17];
uniform vec2 motion;
uniform vec3 eye, side, top, forward, actor, viewOrigin;
uniform vec4 frustum;
uniform float clockTime,treeShake;
uniform int mode, baking;
out vec3 n,p,colour,shadowCoord;
out vec2 st;
out float dist;
void main(){
    n=normal; st=uv; p=pos; colour=dye; dist=0.;
    if(mode==19){
        int id=int(joint+.5);
        mat4 bone=rig[id];
        if(id==2){
            // The jacket panel above the leading leg follows its actual local flexion.
            float front=dot(mix(rig[3][2].xyz,rig[9][2].xyz,smoothstep(-.06,.06,pos.x)),bone[1].xyz);
            float hem=clamp(-pos.z*7.5,0.,1.);
            p.y-=front*hem*.121;
            p.z+=hem*abs(front)*.045;
        }
        if(id==16){
            float t=clamp((.236-pos.z)*2.76,0.,1.);
            float flutter=sin(clockTime*(4.+motion.x*4.)-t*5.+pos.x*9.);
            float lift=.12+.73*motion.x+.29*motion.y;
            float phi=lift*(.35+.65*t)+flutter*.078*t;
            vec2 arm=p.yz-vec2(-.077,.236);
            p.yz=vec2(-.077,.236)+mat2(cos(phi),-sin(phi),sin(phi),cos(phi))*arm;
            p.x+=t*t*flutter*.052;
            n.yz=mat2(cos(phi),-sin(phi),sin(phi),cos(phi))*n.yz;
        }
        p=(bone*vec4(p,1.)).xyz;
        n=normalize(mat3(bone)*n);
        if(id!=1)st=vec2(-1.-uv.x,uv.y+float(id)*2.);
    }
    if(mode==20){
        vec2 center=vec2(normal.x,pos.y);
        vec2 delta=viewOrigin.xy-center;
        vec2 toEye=(baking==1 || dot(delta,delta)<.01) ? vec2(.9409,.3387) : normalize(delta);
        vec2 sideAxis=vec2(-toEye.y,toEye.x);
        float u=pos.x-center.x;
        p.xy=center+sideAxis*u+toEye*(normal.y-abs(u))*.32;
        n=vec3(normal.z,sideAxis);
    }
    if(mode==21 || mode==22){
        float branch=smoothstep(.13,1.85,pos.z-14.6);
        p.x+=branch*(treeShake+.029*sin(2.4*clockTime+.9*pos.y+pos.x));
    }
    vec3 s=p-(baking==2 ? actor+vec3(0.,0.,.71) : vec3(40.,215.,14.));
    vec3 light=vec3(dot(s,vec3(.3387,-.9409,0.)),dot(s,vec3(.4893,.1761,-.8542)),
                    dot(s,vec3(-.8037,-.2893,-.52)));
    light/=baking==2 ? vec3(1.18,1.18,8.) : vec3(113.,106.,185.);
    shadowCoord=light*.5+.5;
    if(baking>0){gl_Position=vec4(light,1.);return;}
    vec2 span=frustum.yw-frustum.xz;
    vec2 mid=frustum.yw+frustum.xz;
    if(mode==5 || mode==25 || mode==33){
        vec2 corner=vec2((gl_VertexID<<1)&2,gl_VertexID&2)*2.-1.;
        gl_Position=vec4(corner,1.,1.);
        vec2 v=.5*(corner*span+mid);
        p=forward+v.x*side+v.y*top;
        return;
    }
    if(mode==36 && (uv.x<.5 || uv.y<.5)){
        float gust=.028*sin(clockTime*1.57+pos.x*.76+pos.y*.44);
        p.xy+=vec2(gust,.54*gust)*(1.-uv.y);
    }
    if(mode==32){
        // Shared actor distance avoids inter-eye differences during transitions.
        float range=length(pos.xy-actor.xy);
        float band=floor(uv.x*.5);
        float farEdge=band<.5 ? 21.5 : (band<1.5 ? 16. : 8.);
        float fade=smoothstep(farEdge*.71,farEdge,range);
        float weight=uv.y;
        float breeze=sin(.76*pos.x+.44*pos.y+clockTime*1.59);
        float flutter=sin(2.3*pos.y-.43*pos.x-clockTime*2.19);
        p.xy+=vec2(.136*breeze+.053*flutter,.065*breeze)*weight*weight;
        p.z-=fade*(.049+1.64*weight);
        st.x-=2.*band;
    }
    if(mode==2 || mode==10 || mode==31){
        float weight=mode==10 ? uv.y : 1.-uv.y;
        p.x+=.048*sin(1.7*clockTime+pos.x+.67*pos.y)*clamp(weight,0.,1.);
    }
    vec3 r=p-eye;
    float d=dot(r,forward);
    vec2 screen=vec2(dot(r,side),dot(r,top));
    const float closeZ=.065, farZ=1940.;
    gl_Position=vec4((2.*screen-mid*d)/span,((farZ+closeZ)*d-2.*farZ*closeZ)/(farZ-closeZ),d);
    dist=length(r);
}
