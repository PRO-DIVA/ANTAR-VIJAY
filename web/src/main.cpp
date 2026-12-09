#include <iostream>
#include <vector>
#include <cmath>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#include <GLFW/glfw3.h>
#include <emscripten.h>
#else
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#endif

using namespace std;

static const float PI = 3.14159265f;
struct V3 { float x, y, z; };
V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float len3(V3 a) { return sqrtf(dot(a, a)); }
V3 norm(V3 a) { float l = len3(a); return l < 1e-6f ? V3{ 0, 1, 0 } : a * (1.0f / l); }
V3 lerp3(V3 a, V3 b, float t) { return a + (b - a) * t; }
float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
float smooth01(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }

struct M4 { float m[16]; };
M4 ident() { M4 r; for (int i = 0; i < 16; i++) r.m[i] = 0; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
M4 mul(const M4& a, const M4& b)
{
    M4 r;
    for (int c = 0; c < 4; c++)
        for (int rr = 0; rr < 4; rr++)
        {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
            r.m[c * 4 + rr] = s;
        }
    return r;
}
M4 translateM(V3 t) { M4 r = ident(); r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
M4 scaleM(V3 s) { M4 r = ident(); r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
M4 rotY(float a) { M4 r = ident(); float c = cosf(a), s = sinf(a); r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r; }
M4 rotX(float a) { M4 r = ident(); float c = cosf(a), s = sinf(a); r.m[5] = c; r.m[9] = -s; r.m[6] = s; r.m[10] = c; return r; }
M4 rotZ(float a) { M4 r = ident(); float c = cosf(a), s = sinf(a); r.m[0] = c; r.m[4] = -s; r.m[1] = s; r.m[5] = c; return r; }
M4 rotAxis(V3 u, float a)
{
    M4 r = ident(); float c = cosf(a), s = sinf(a), t = 1 - c;
    r.m[0] = c + u.x * u.x * t;       r.m[4] = u.x * u.y * t - u.z * s; r.m[8] = u.x * u.z * t + u.y * s;
    r.m[1] = u.y * u.x * t + u.z * s; r.m[5] = c + u.y * u.y * t;       r.m[9] = u.y * u.z * t - u.x * s;
    r.m[2] = u.z * u.x * t - u.y * s; r.m[6] = u.z * u.y * t + u.x * s; r.m[10] = c + u.z * u.z * t;
    return r;
}
M4 alignY(V3 d)
{
    V3 y = { 0, 1, 0 };
    float dp = dot(y, d);
    if (dp > 0.99999f) return ident();
    if (dp < -0.99999f) return rotX(PI);
    return rotAxis(norm(cross(y, d)), acosf(dp));
}
M4 perspectiveM(float fovy, float asp, float n, float f)
{
    M4 r; for (int i = 0; i < 16; i++) r.m[i] = 0;
    float t = 1.0f / tanf(fovy * 0.5f);
    r.m[0] = t / asp; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f);
    return r;
}
M4 lookAtM(V3 e, V3 c, V3 up)
{
    V3 f = norm(c - e), s = norm(cross(f, up)), u = cross(s, f);
    M4 r = ident();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, e); r.m[13] = -dot(u, e); r.m[14] = dot(f, e);
    return r;
}
M4 orthoM(float l, float r_, float b, float t, float n, float f)
{
    M4 r = ident();
    r.m[0] = 2 / (r_ - l); r.m[5] = 2 / (t - b); r.m[10] = -2 / (f - n);
    r.m[12] = -(r_ + l) / (r_ - l); r.m[13] = -(t + b) / (t - b); r.m[14] = -(f + n) / (f - n);
    return r;
}
V3 rotYv(V3 v, float a) { float c = cosf(a), s = sinf(a); return { c * v.x + s * v.z, v.y, -s * v.x + c * v.z }; }

float frand() { return rand() / (float)RAND_MAX; }
float frange(float a, float b) { return a + (b - a) * frand(); }
V3 randDir() { float z = frange(-1, 1), t = frange(0, 2 * PI), r = sqrtf(max(0.0f, 1 - z * z)); return { r * cosf(t), z, r * sinf(t) }; }

struct Col { float r, g, b; };
Col mixc(Col a, Col b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
Col mulc(Col c, float k) { return { min(c.r * k, 1.0f), min(c.g * k, 1.0f), min(c.b * k, 1.0f) }; }

// ----------------------------------------------------------------------------
//  Game data / state (same story + logic as before)
// ----------------------------------------------------------------------------
int currentEmotion = 0;
bool challengesCompleted = false;

struct Emotion { string name; string description; };
Emotion emotions[10] =
{
    {"KAAM", "DESIRE CAN DISTRACT US FROM OUR TRUE PURPOSE."},
    {"KRODHA", "ANGER CAN DESTROY PEACE AND UNDERSTANDING."},
    {"MOHA", "ATTACHMENT CAN MAKE US LOSE SIGHT OF REALITY."},
    {"LOBHA", "GREED MAKES US FORGET THE VALUE OF ENOUGH."},
    {"MADA", "PRIDE PREVENTS US FROM ACCEPTING OUR MISTAKES."},
    {"JALAN", "JEALOUSY STOPS US FROM APPRECIATING OTHERS."},
    {"GHRINA", "HATRED CREATES DISTANCE AND DESTROYS COMPASSION."},
    {"BHAYA", "FEAR CAN STOP US FROM MOVING FORWARD."},
    {"BUDDHI", "WISDOM MUST GUIDE OUR THOUGHTS AND ACTIONS."},
    {"AHAMKARA", "EGO MAKES US BELIEVE WE ARE ALWAYS RIGHT."}
};

enum Scene { INTRO, JOURNEY, EXITING };
Scene currentScene = INTRO;
bool transitionActive = false;
Scene nextScene = INTRO;
float transitionProgress = 0.0f;
float transitionSpeed = 1.4f;
float introProgress = 0.0f;
static bool mouseWasPressed = false;

enum GameplayState { WAITING, SHOOTING, EXPLODING, NEXT_EMOTION, VICTORY };
GameplayState gameState = WAITING;
float arrowAnimProgress = 0.0f;
float explosionAnimProgress = 0.0f;
bool headDefeated[10] = { false };
float defeatTime[10] = { 0 };
float victoryAnimTimer = 0.0f;

float gTime = 0.0f;
float gScroll = 0.0f;

// ----------------------------------------------------------------------------
//  Shaders
// ----------------------------------------------------------------------------
const char* mainVS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aN;
layout(location=2) in vec2 aUV;
uniform mat4 uModel;
uniform mat4 uVP;
uniform mat4 uLVP;
uniform float uTime;
uniform float uTaper;
uniform int uUseTaper;
uniform float uWave;
uniform int uDepthOnly;
out vec3 vWorld;
out vec3 vN;
out vec3 vObj;
out vec2 vUV;
out vec4 vLS;
void main(){
    vec3 p = aPos;
    vec3 n = aN;
    if(uUseTaper==1){
        float t = clamp(p.y,0.0,1.0);
        p.xz *= mix(1.0,uTaper,t);
        if(abs(n.y)<0.5) n = normalize(vec3(n.x,(1.0-uTaper),n.z));
    }
    if(uWave>0.0){
        float ph = uTime*3.0 + aUV.x*6.0 + aUV.y*2.0;
        p.z += sin(ph)*uWave*aUV.x;
        p.y += sin(uTime*2.3+aUV.x*5.0)*uWave*0.3*aUV.x;
        n = normalize(vec3(n.x,n.y,n.z+cos(ph)*uWave*aUV.x*2.0));
    }
    vec4 wp = uModel*vec4(p,1.0);
    vWorld = wp.xyz;
    vObj = aPos;
    vUV = aUV;
    vN = normalize(mat3(transpose(inverse(uModel)))*n);
    vLS = uLVP*wp;
    gl_Position = (uDepthOnly==1) ? uLVP*wp : uVP*wp;
}
)GLSL";

const char* mainFS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
in vec3 vWorld;
in vec3 vN;
in vec3 vObj;
in vec2 vUV;
in vec4 vLS;
out vec4 FragColor;

uniform vec3 uColor;
uniform int uType;
uniform float uSpec;
uniform float uEmis;
uniform float uScale;
uniform float uTime;
uniform vec3 uCam;
uniform vec3 uSunDir;
uniform vec3 uSunCol;
uniform vec3 uFillDir;
uniform vec3 uFillCol;
uniform vec3 uSkyAmb;
uniform vec3 uGndAmb;
uniform vec3 uFogCol;
uniform float uFogDen;
uniform vec3 uLP[8];
uniform vec3 uLC[8];
uniform int uNL;
uniform sampler2D uShadow;
uniform int uDepthOnly;
uniform int uShadowOn;

float hash(vec3 p){ p = fract(p*0.3183099+0.1); p *= 17.0; return fract(p.x*p.y*p.z*(p.x+p.y+p.z)); }
float noise(vec3 x){
    vec3 i = floor(x); vec3 f = fract(x); f = f*f*(3.0-2.0*f);
    return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),f.x), mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x), mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);
}
float fbm(vec3 p){ float a=0.5,s=0.0; for(int i=0;i<4;i++){ s+=a*noise(p); p*=2.03; a*=0.5; } return s; }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }

vec2 stoneUV(vec3 p, vec3 n){
    if(abs(n.y)>0.7) return p.xz;
    if(abs(n.x)>abs(n.z)) return p.zy;
    return p.xy;
}

float H(vec3 p, vec3 n){
    if(uType==1) return noise(p*55.0)*0.5+noise(p*18.0)*0.5;
    if(uType==2) return (abs(sin(p.x*140.0))*0.5+abs(sin(p.y*140.0))*0.5)*0.35+fbm(p*7.0)*1.2;
    if(uType==3) return fbm(p*30.0)*0.4+noise(p*12.0)*0.3;
    if(uType==4) return fbm(p*4.0)+noise(p*22.0)*0.6;
    if(uType==5){
        float b = fbm(p*9.0)*0.5;
        if(uScale>0.0){
            vec2 uv = stoneUV(p,n)/vec2(0.55,0.26)*uScale;
            float row = floor(uv.y);
            uv.x += mod(row,2.0)*0.5;
            vec2 f = fract(uv);
            float m = smoothstep(0.0,0.07,f.x)*smoothstep(0.0,0.10,f.y);
            b += m*0.8;
        }
        return b;
    }
    if(uType==6) return sin(p.x*24.0+fbm(p*3.0)*4.0)*0.3+noise(p*30.0)*0.3;
    return 0.0;
}

float shadowCalc(float ndl){
    vec3 p = vLS.xyz/vLS.w*0.5+0.5;
    if(p.z>1.0||p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0) return 1.0;
    float bias = max(0.0025*(1.0-ndl),0.0006);
    float sh = 0.0;
    vec2 ts = 1.0/vec2(textureSize(uShadow,0));
    for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++){
        float d = texture(uShadow,p.xy+vec2(x,y)*ts).r;
        sh += (p.z-bias>d) ? 0.0 : 1.0;
    }
    return sh/9.0;
}

void main(){
    if(uDepthOnly==1){ FragColor = vec4(1.0); return; }

    vec3 N = normalize(vN);
    if(!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam-vWorld);
    float camDist = length(uCam-vWorld);

    if(uType==7){
        vec3 c = uColor*uEmis;
        float f = 1.0-exp(-camDist*uFogDen*0.5);
        c = mix(c,uFogCol,f*0.5);
        FragColor = vec4(pow(aces(c),vec3(1.0/2.2)),1.0);
        return;
    }

    vec3 P = (uType==4||uType==5) ? vWorld : vObj;
    vec3 col = uColor;
    float bk = 0.0;
    float shin = 16.0;

    if(uType==1){
        col *= 0.88+0.24*noise(P*9.0);
        col = mix(col,col*vec3(1.12,0.86,0.80),noise(P*30.0)*0.5);
        bk = 0.0035; shin = 32.0;
    } else if(uType==2){
        col *= 0.85+0.30*(0.5+0.5*sin(P.x*140.0)*sin(P.y*140.0));
        col *= 0.78+0.44*fbm(P*6.0);
        bk = 0.0025;
    } else if(uType==3){
        col *= 0.85+0.3*fbm(P*18.0);
        bk = 0.003; shin = 90.0;
    } else if(uType==4){
        float n1 = fbm(P*0.35);
        vec3 dirt1 = vec3(0.30,0.20,0.14);
        vec3 dirt2 = vec3(0.20,0.13,0.10);
        vec3 ash = vec3(0.08,0.06,0.06);
        vec3 g = mix(dirt1,dirt2,smoothstep(0.35,0.7,n1));
        g = mix(g,ash,smoothstep(0.55,0.8,fbm(P*0.8+7.0))*0.7);
        float cr = abs(noise(vec3(P.xz*0.9,0.0))-0.5);
        g *= mix(0.25,1.0,smoothstep(0.0,0.035,cr));
        g = mix(g,vec3(0.22,0.03,0.02),smoothstep(0.62,0.78,fbm(P*0.5+31.0))*0.55);
        g *= 0.8+0.4*noise(P*18.0);
        col *= g;
        bk = 0.006; shin = 10.0;
    } else if(uType==5){
        vec3 base = col*(0.8+0.4*fbm(P*5.0));
        if(uScale>0.0){
            vec2 uv = stoneUV(P,N)/vec2(0.55,0.26)*uScale;
            float row = floor(uv.y);
            uv.x += mod(row,2.0)*0.5;
            vec2 f = fract(uv);
            float m = smoothstep(0.0,0.07,f.x)*smoothstep(0.0,0.10,f.y);
            float v = hash(vec3(floor(uv),row));
            base *= 0.75+0.5*v;
            base = mix(base*0.25,base,m);
        }
        col = base;
        bk = 0.004;
    } else if(uType==6){
        float gr = 0.5+0.5*sin(P.x*24.0+fbm(P*3.0)*4.0);
        col = mix(uColor*0.65,uColor*1.2,gr);
        bk = 0.004;
    } else if(uType==8){
        vec2 q = vUV*2.0-1.0;
        float r = length(q);
        float a = atan(q.y,q.x);
        vec3 c = vec3(0.07,0.025,0.05);
        if(r<1.0){
            float p1 = 0.30*(0.7+0.3*cos(a*8.0));
            float seg = floor((a+3.14159)*6.0/3.14159);
            vec3 pk = (mod(seg,2.0)<1.0) ? vec3(1.0,0.35,0.45) : vec3(1.0,0.75,0.2);
            if(r<p1) c = vec3(0.95,0.25,0.12);
            else if(r<0.55) c = mix(c,pk,smoothstep(0.0,0.05,abs(cos(a*6.0))*0.5+0.5-(r-0.3)*1.2)*0.9+0.1);
            else if(r<0.8) c = (fract(a*10.0/3.14159)>0.5) ? vec3(0.96,0.94,0.85) : vec3(0.35,0.75,0.40);
            else if(r<0.92) c = mix(vec3(1.0,0.8,0.3),vec3(0.9,0.3,0.2),step(0.5,fract(a*20.0/3.14159)));
            if(r<0.07) c = vec3(1.0,0.85,0.35);
        }
        col = c;
    }

    if(bk>0.0){
        float e = 0.002;
        float h0 = H(P,N);
        vec3 g = vec3(H(P+vec3(e,0,0),N)-h0, H(P+vec3(0,e,0),N)-h0, H(P+vec3(0,0,e),N)-h0)/e;
        N = normalize(N - bk*(g-N*dot(g,N)));
    }

    float ndl = max(dot(N,uSunDir),0.0);
    float sh = (uShadowOn==1) ? shadowCalc(ndl) : 1.0;
    float NdotV = max(dot(N,V),0.0);
    vec3 amb = mix(uGndAmb,uSkyAmb,N.y*0.5+0.5);
    float wrap = (uType==1) ? clamp((dot(N,uSunDir)+0.35)/1.35,0.0,1.0) : ndl;

    vec3 diff = uSunCol*wrap*sh + uFillCol*max(dot(N,uFillDir),0.0);
    vec3 spec = uSunCol*pow(max(dot(N,normalize(uSunDir+V)),0.0),shin)*uSpec*sh*ndl;

    for(int i=0;i<8;i++){
        if(i>=uNL) break;
        vec3 d = uLP[i]-vWorld;
        float dist = length(d);
        vec3 Ld = d/dist;
        float att = 1.0/(1.0+0.25*dist+0.09*dist*dist);
        float nl = max(dot(N,Ld),0.0);
        diff += uLC[i]*nl*att;
        spec += uLC[i]*pow(max(dot(N,normalize(Ld+V)),0.0),shin)*uSpec*att*nl;
    }

    vec3 color = col*(amb+diff)+spec;

    if(uType==1){
        color += col*vec3(0.55,0.12,0.06)*pow(1.0-NdotV,2.0)*0.25*(uSunCol+uFillCol);
    }
    if(uType==1||uType==2){
        color += pow(1.0-NdotV,3.0)*uSkyAmb*0.35;
    }
    if(uType==3){
        vec3 R = reflect(-V,N);
        vec3 env = mix(uGndAmb*1.5, uSkyAmb*2.0+uSunCol*pow(max(dot(R,uSunDir),0.0),24.0)*1.5+vec3(0.15,0.08,0.05), smoothstep(-0.2,0.4,R.y));
        float fr = 0.55+0.45*pow(1.0-NdotV,2.0);
        color = uColor*0.25*(amb+diff)*0.6 + env*uColor*fr + spec*0.5;
    }

    float fog = 1.0-exp(-camDist*uFogDen);
    float hf = exp(-max(vWorld.y,0.0)*0.08);
    fog = clamp(fog*(0.55+0.45*hf),0.0,1.0);
    color = mix(color,uFogCol,fog);

    color = aces(color);
    color = pow(color,vec3(1.0/2.2));
    FragColor = vec4(color,1.0);
}
)GLSL";

const char* skyVS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
out vec2 vP;
void main(){
    vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2));
    vP = p*2.0-1.0;
    gl_Position = vec4(vP,1.0,1.0);
}
)GLSL";

const char* skyFS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
in vec2 vP;
out vec4 FragColor;
uniform vec3 uRight; uniform vec3 uUp; uniform vec3 uFwd;
uniform float uTan; uniform float uAsp; uniform float uTime;
uniform vec3 uSunDir; uniform vec3 uSunCol;
uniform vec3 uHor; uniform vec3 uMid; uniform vec3 uTop;
uniform float uStars; uniform int uMoon; uniform vec3 uMoonDir;
uniform vec3 uGlowDir; uniform vec3 uGlowCol;

float hash(vec3 p){ p = fract(p*0.3183099+0.1); p *= 17.0; return fract(p.x*p.y*p.z*(p.x+p.y+p.z)); }
float noise(vec3 x){
    vec3 i = floor(x); vec3 f = fract(x); f = f*f*(3.0-2.0*f);
    return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),f.x), mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x), mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);
}
float fbm(vec3 p){ float a=0.5,s=0.0; for(int i=0;i<5;i++){ s+=a*noise(p); p*=2.03; a*=0.5; } return s; }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }

void main(){
    vec3 d = normalize(uFwd+uRight*vP.x*uTan*uAsp+uUp*vP.y*uTan);
    float h = d.y;
    vec3 col = mix(uHor,uMid,smoothstep(-0.05,0.25,h));
    col = mix(col,uTop,smoothstep(0.2,0.9,h));
    col = mix(uHor*0.35,col,smoothstep(-0.3,0.0,h));

    float sd = max(dot(d,uSunDir),0.0);
    col += uSunCol*(pow(sd,6.0)*0.35+pow(sd,60.0)*0.8+smoothstep(0.9985,0.9995,sd)*6.0);
    float gd = max(dot(d,uGlowDir),0.0);
    col += uGlowCol*pow(gd,8.0)*exp(-abs(h)*6.0)*0.8;

    if(uStars>0.0 && h>0.02){
        vec3 sp = d*180.0; vec3 id = floor(sp);
        float r = hash(id); vec3 f = fract(sp)-0.5;
        float s = (1.0-smoothstep(0.0,0.18,length(f)))*step(0.985,r);
        col += vec3(1.0,0.95,0.9)*s*uStars*(0.5+0.5*sin(uTime*2.0+r*40.0))*smoothstep(0.02,0.3,h);
    }
    if(uMoon==1){
        float md = dot(d,normalize(uMoonDir));
        float disc = smoothstep(0.9988,0.9992,md);
        col = mix(col,vec3(0.9,0.92,1.0)*(0.8+0.2*fbm(d*40.0)),disc);
        col += vec3(0.4,0.5,0.8)*pow(max(md,0.0),90.0)*0.4;
    }
    if(h>0.01){
        vec2 uv = d.xz/(h+0.12)*0.9;
        float cl = fbm(vec3(uv*1.3+vec2(uTime*0.01,0.0),uTime*0.004));
        cl = smoothstep(0.48,0.85,cl);
        float fade = smoothstep(0.0,0.2,h)*(1.0-smoothstep(0.6,1.0,h)*0.5);
        vec3 cc = mix(uMid*1.5+uSunCol*0.25,uHor*1.4+uSunCol*0.4,exp(-h*3.0));
        cc = mix(cc,cc*0.25,fbm(vec3(uv*3.0,1.0))*0.7);
        col = mix(col,cc,cl*fade*0.85);
    }
    col = pow(aces(col),vec3(1.0/2.2));
    FragColor = vec4(col,1.0);
}
)GLSL";

const char* partVS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
layout(location=2) in vec2 aUV;
uniform mat4 uVP;
out vec4 vC;
out vec2 vUV;
void main(){ vC = aCol; vUV = aUV; gl_Position = uVP*vec4(aPos,1.0); }
)GLSL";

const char* partFS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
in vec4 vC;
in vec2 vUV;
out vec4 FragColor;
void main(){
    float r = length(vUV-0.5)*2.0;
    float f = pow(clamp(1.0-r,0.0,1.0),1.8);
    FragColor = vec4(vC.rgb,vC.a*f);
}
)GLSL";

const char* uiVS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
layout(location=0) in vec2 aPos;
layout(location=1) in vec3 aColor;
layout(location=2) in float aAlpha;
out vec4 vCol;
void main(){ gl_Position = vec4(aPos,0.0,1.0); vCol = vec4(aColor,aAlpha); }
)GLSL";

const char* uiFS = R"GLSL(
#version 300 es
precision highp float;
precision highp int;
in vec4 vCol;
out vec4 FragColor;
void main(){ FragColor = vCol; }
)GLSL";

GLuint createShader(GLenum type, const char* source)
{
    while (*source == '\n' || *source == '\r' ||
           *source == ' ' || *source == '\t')
    {
        source++;
    }

    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char info[1024];
        glGetShaderInfoLog(shader, 1024, NULL, info);
        cout << "Shader Error: " << info << endl;
    }

    return shader;
}

GLuint createProgram(const char* vs, const char* fs)
{
    GLuint v = createShader(GL_VERTEX_SHADER, vs);
    GLuint f = createShader(GL_FRAGMENT_SHADER, fs);
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    int success;
    glGetProgramiv(p, GL_LINK_STATUS, &success);
    if (!success)
    {
        char info[1024];
        glGetProgramInfoLog(p, 1024, NULL, info);
        cout << "Program Link Error: " << info << endl;
    }
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

// uniform locations
GLuint progMain = 0, progSky = 0, progPart = 0, progUI = 0;
struct Loc
{
    GLint model, vp, lvp, time, taper, useTaper, wave, depthOnly, color, type, spec, emis, scale, cam,
        sunDir, sunCol, fillDir, fillCol, skyAmb, gndAmb, fogCol, fogDen, lp, lc, nl, shadow, shadowOn;
} L;
struct SkyLoc
{
    GLint right, up, fwd, tanH, asp, time, sunDir, sunCol, hor, mid, top, stars, moon, moonDir, glowDir, glowCol;
} SL;
GLint partVPLoc = 0;

void fetchLocs()
{
    GLuint p = progMain;
#define G(n, s) L.n = glGetUniformLocation(p, s)
    G(model, "uModel"); G(vp, "uVP"); G(lvp, "uLVP"); G(time, "uTime"); G(taper, "uTaper"); G(useTaper, "uUseTaper");
    G(wave, "uWave"); G(depthOnly, "uDepthOnly"); G(color, "uColor"); G(type, "uType"); G(spec, "uSpec"); G(emis, "uEmis");
    G(scale, "uScale"); G(cam, "uCam"); G(sunDir, "uSunDir"); G(sunCol, "uSunCol"); G(fillDir, "uFillDir"); G(fillCol, "uFillCol");
    G(skyAmb, "uSkyAmb"); G(gndAmb, "uGndAmb"); G(fogCol, "uFogCol"); G(fogDen, "uFogDen"); G(lp, "uLP"); G(lc, "uLC");
    G(nl, "uNL"); G(shadow, "uShadow"); G(shadowOn, "uShadowOn");
#undef G
    p = progSky;
#define G(n, s) SL.n = glGetUniformLocation(p, s)
    G(right, "uRight"); G(up, "uUp"); G(fwd, "uFwd"); G(tanH, "uTan"); G(asp, "uAsp"); G(time, "uTime");
    G(sunDir, "uSunDir"); G(sunCol, "uSunCol"); G(hor, "uHor"); G(mid, "uMid"); G(top, "uTop"); G(stars, "uStars");
    G(moon, "uMoon"); G(moonDir, "uMoonDir"); G(glowDir, "uGlowDir"); G(glowCol, "uGlowCol");
#undef G
    partVPLoc = glGetUniformLocation(progPart, "uVP");
}

// ----------------------------------------------------------------------------
//  Meshes (interleaved pos3 normal3 uv2)
// ----------------------------------------------------------------------------
struct Mesh { GLuint vao = 0, vbo = 0; int count = 0; };

void pv(vector<float>& v, V3 p, V3 n, float u, float w)
{
    v.push_back(p.x); v.push_back(p.y); v.push_back(p.z);
    v.push_back(n.x); v.push_back(n.y); v.push_back(n.z);
    v.push_back(u); v.push_back(w);
}

Mesh uploadMesh(const vector<float>& v)
{
    Mesh m;
    m.count = (int)(v.size() / 8);
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glEnableVertexAttribArray(2);
    return m;
}

Mesh makeSphere(int sg, int st)
{
    vector<float> v;
    auto P = [&](int i, int j) { float th = PI * j / st, ph = 2 * PI * i / sg; return V3{ sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph) }; };
    for (int j = 0; j < st; j++)
        for (int i = 0; i < sg; i++)
        {
            V3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1);
            float u0 = (float)i / sg, u1 = (float)(i + 1) / sg, v0 = (float)j / st, v1 = (float)(j + 1) / st;
            pv(v, a, a, u0, v0); pv(v, b, b, u1, v0); pv(v, c, c, u1, v1);
            pv(v, a, a, u0, v0); pv(v, c, c, u1, v1); pv(v, d, d, u0, v1);
        }
    return uploadMesh(v);
}

Mesh makeTube(int seg)
{
    vector<float> v;
    for (int i = 0; i < seg; i++)
    {
        float a0 = 2 * PI * i / seg, a1 = 2 * PI * (i + 1) / seg;
        V3 n0 = { cosf(a0), 0, sinf(a0) }, n1 = { cosf(a1), 0, sinf(a1) };
        float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;
        pv(v, n0, n0, u0, 0); pv(v, n1, n1, u1, 0); pv(v, n1 + V3{ 0, 1, 0 }, n1, u1, 1);
        pv(v, n0, n0, u0, 0); pv(v, n1 + V3{ 0, 1, 0 }, n1, u1, 1); pv(v, n0 + V3{ 0, 1, 0 }, n0, u0, 1);
        V3 dn = { 0, -1, 0 }, up = { 0, 1, 0 };
        pv(v, { 0, 0, 0 }, dn, 0.5f, 0.5f); pv(v, n1, dn, 0, 0); pv(v, n0, dn, 1, 0);
        pv(v, { 0, 1, 0 }, up, 0.5f, 0.5f); pv(v, n0 + V3{ 0, 1, 0 }, up, 0, 0); pv(v, n1 + V3{ 0, 1, 0 }, up, 1, 0);
    }
    return uploadMesh(v);
}

Mesh makeBox()
{
    vector<float> v;
    V3 ns[6] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
    for (int f = 0; f < 6; f++)
    {
        V3 n = ns[f];
        V3 u = (fabsf(n.y) > 0.5f) ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 };
        V3 w = cross(n, u);
        V3 c00 = n * 0.5f - u * 0.5f - w * 0.5f, c10 = n * 0.5f + u * 0.5f - w * 0.5f;
        V3 c11 = n * 0.5f + u * 0.5f + w * 0.5f, c01 = n * 0.5f - u * 0.5f + w * 0.5f;
        pv(v, c00, n, 0, 0); pv(v, c10, n, 1, 0); pv(v, c11, n, 1, 1);
        pv(v, c00, n, 0, 0); pv(v, c11, n, 1, 1); pv(v, c01, n, 0, 1);
    }
    return uploadMesh(v);
}

Mesh makeTorus(float r, int us, int vs)
{
    vector<float> v;
    auto P = [&](int i, int j, V3& n)
    {
        float u = 2 * PI * i / us, w = 2 * PI * j / vs;
        n = { cosf(w) * cosf(u), sinf(w), cosf(w) * sinf(u) };
        return V3{ (1 + r * cosf(w)) * cosf(u), r * sinf(w), (1 + r * cosf(w)) * sinf(u) };
    };
    for (int i = 0; i < us; i++)
        for (int j = 0; j < vs; j++)
        {
            V3 n00, n10, n11, n01;
            V3 a = P(i, j, n00), b = P(i + 1, j, n10), c = P(i + 1, j + 1, n11), d = P(i, j + 1, n01);
            pv(v, a, n00, 0, 0); pv(v, b, n10, 1, 0); pv(v, c, n11, 1, 1);
            pv(v, a, n00, 0, 0); pv(v, c, n11, 1, 1); pv(v, d, n01, 0, 1);
        }
    return uploadMesh(v);
}

Mesh makeCloth(int nx, int ny)
{
    vector<float> v;
    V3 n = { 0, 0, 1 };
    for (int i = 0; i < nx; i++)
        for (int j = 0; j < ny; j++)
        {
            float x0 = (float)i / nx, x1 = (float)(i + 1) / nx, y0 = (float)j / ny, y1 = (float)(j + 1) / ny;
            pv(v, { x0, y0 - 0.5f, 0 }, n, x0, y0); pv(v, { x1, y0 - 0.5f, 0 }, n, x1, y0); pv(v, { x1, y1 - 0.5f, 0 }, n, x1, y1);
            pv(v, { x0, y0 - 0.5f, 0 }, n, x0, y0); pv(v, { x1, y1 - 0.5f, 0 }, n, x1, y1); pv(v, { x0, y1 - 0.5f, 0 }, n, x0, y1);
        }
    return uploadMesh(v);
}

Mesh makeQuadXZ()
{
    vector<float> v;
    V3 n = { 0, 1, 0 };
    pv(v, { -1, 0, -1 }, n, 0, 0); pv(v, { 1, 0, -1 }, n, 1, 0); pv(v, { 1, 0, 1 }, n, 1, 1);
    pv(v, { -1, 0, -1 }, n, 0, 0); pv(v, { 1, 0, 1 }, n, 1, 1); pv(v, { -1, 0, 1 }, n, 0, 1);
    return uploadMesh(v);
}

// ----------------------------------------------------------------------------
//  Terrain
// ----------------------------------------------------------------------------
float hash1(float x, float z) { float s = sinf(x * 127.1f + z * 311.7f) * 43758.5453f; return s - floorf(s); }
float vnoise(float x, float z)
{
    float ix = floorf(x), iz = floorf(z), fx = x - ix, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
    float a = hash1(ix, iz), b = hash1(ix + 1, iz), c = hash1(ix, iz + 1), d = hash1(ix + 1, iz + 1);
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}
float terrainH(float x, float z)
{
    float ex = x / 20.0f, ez = z / 13.0f;
    float r = sqrtf(ex * ex + ez * ez);
    float outside = smooth01((r - 1.0f) / 1.2f);
    float n = vnoise(x * 0.08f, z * 0.08f) * 2 - 1;
    float n2 = vnoise(x * 0.3f, z * 0.3f) * 2 - 1;
    float hills = outside * (3.0f * n + 1.4f * n2);
    float back = clamp01((-z - 22.0f) / 30.0f);
    hills += back * back * 14.0f * (0.6f + 0.4f * vnoise(x * 0.05f + 7, z * 0.05f));
    return 0.04f * n2 * (1.0f - outside) + hills;
}

Mesh makeTerrain()
{
    vector<float> v;
    const float x0 = -110, x1 = 110, z0 = -110, z1 = 48, st = 1.25f;
    auto N = [&](float x, float z)
    {
        float e = 0.6f;
        return norm(V3{ terrainH(x - e, z) - terrainH(x + e, z), 2 * e, terrainH(x, z - e) - terrainH(x, z + e) });
    };
    for (float z = z0; z < z1; z += st)
        for (float x = x0; x < x1; x += st)
        {
            float xs[4] = { x, x + st, x + st, x }, zs[4] = { z, z, z + st, z + st };
            V3 p[4], n[4];
            for (int k = 0; k < 4; k++) { p[k] = { xs[k], terrainH(xs[k], zs[k]), zs[k] }; n[k] = N(xs[k], zs[k]); }
            int idx[6] = { 0, 1, 2, 0, 2, 3 };
            for (int k = 0; k < 6; k++) pv(v, p[idx[k]], n[idx[k]], 0, 0);
        }
    return uploadMesh(v);
}

Mesh gSphere, gTube, gBox, gTorus, gTorusFat, gCloth, gQuad, gTerrain;

// ----------------------------------------------------------------------------
//  Materials / drawing
// ----------------------------------------------------------------------------
struct Mat { V3 c; int type; float spec, emis, sc; };
Mat mk(float r, float g, float b, int type = 0, float spec = 0.2f, float emis = 0.0f, float sc = 1.0f)
{
    return { { r, g, b }, type, spec, emis, sc };
}

bool gShadowPass = false;

void drawMesh(const Mesh& m, const M4& model, const Mat& mat, float taper = -1.0f, float wave = 0.0f, bool cast = true)
{
    if (gShadowPass)
    {
        if (mat.type == 7 || !cast) return;
        if (fabsf(model.m[12]) > 24 || fabsf(model.m[14]) > 24) return;
    }
    glUniformMatrix4fv(L.model, 1, GL_FALSE, model.m);
    glUniform3f(L.color, mat.c.x, mat.c.y, mat.c.z);
    glUniform1i(L.type, mat.type);
    glUniform1f(L.spec, mat.spec);
    glUniform1f(L.emis, mat.emis);
    glUniform1f(L.scale, mat.sc);
    glUniform1i(L.useTaper, taper >= 0.0f ? 1 : 0);
    glUniform1f(L.taper, taper >= 0.0f ? taper : 1.0f);
    glUniform1f(L.wave, wave);
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES, 0, m.count);
}

M4 gBase;   // character-local base transform

void drawP(const Mesh& m, V3 pos, V3 sc, const Mat& mat, const M4* rot = nullptr, float wave = 0.0f)
{
    M4 mdl = mul(gBase, translateM(pos));
    if (rot) mdl = mul(mdl, *rot);
    mdl = mul(mdl, scaleM(sc));
    drawMesh(m, mdl, mat, -1.0f, wave);
}

// tapered tube from a (radius w0) to b (radius w1); thick overrides z-radius
void drawLimb(V3 a, V3 b, float w0, float w1, const Mat& mat, float thick = -1.0f)
{
    V3 d = b - a;
    float Ln = len3(d);
    if (Ln < 1e-5f) return;
    d = d * (1.0f / Ln);
    M4 mdl = mul(gBase, translateM(a));
    mdl = mul(mdl, alignY(d));
    mdl = mul(mdl, scaleM({ w0, Ln, thick > 0 ? thick : w0 }));
    drawMesh(gTube, mdl, mat, w1 / w0);
}

void drawRing(V3 pos, V3 axis, float R, const Mat& mat, bool fat = false)
{
    M4 mdl = mul(gBase, translateM(pos));
    mdl = mul(mdl, alignY(norm(axis)));
    mdl = mul(mdl, scaleM({ R, R, R }));
    drawMesh(fat ? gTorusFat : gTorus, mdl, mat);
}

V3 ik2(V3 a, V3 t, float l1, float l2, V3 pole, V3& endOut)
{
    V3 d = t - a;
    float dist = len3(d);
    float maxd = l1 + l2 - 0.002f;
    if (dist > maxd) { d = d * (maxd / dist); dist = maxd; t = a + d; }
    if (dist < 0.05f) dist = 0.05f;
    endOut = t;
    V3 dir = d * (1.0f / dist);
    float x = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist);
    float h = sqrtf(max(l1 * l1 - x * x, 0.0f));
    V3 pp = pole - dir * dot(pole, dir);
    pp = norm(pp);
    return a + dir * x + pp * h;
}

// ----------------------------------------------------------------------------
//  Props / fires / lights
// ----------------------------------------------------------------------------
struct Prop { const Mesh* m; M4 model; Mat mat; float taper; float wave; bool cast; };
struct Fire { V3 p; float size; float seed; V3 col; float k; bool light; };
struct Sol { V3 pos; float yaw; int team; };

vector<Prop> battleProps, introProps, victoryProps;
vector<Fire> battleFires, introFires, victoryFires;
vector<Sol> soldiers;
vector<V3> bulbs;
vector<Prop>* tgt = nullptr;

void addProp(const Mesh* m, V3 pos, V3 sc, M4 rot, const Mat& mat, float taper = -1, float wave = 0, bool cast = true)
{
    M4 mdl = mul(translateM(pos), mul(rot, scaleM(sc)));
    tgt->push_back({ m, mdl, mat, taper, wave, cast });
}
void addLimbProp(V3 a, V3 b, float w0, float w1, const Mat& mat, float thick = -1)
{
    V3 d = b - a; float Ln = len3(d); if (Ln < 1e-5f) return;
    M4 mdl = mul(translateM(a), mul(alignY(d * (1.0f / Ln)), scaleM({ w0, Ln, thick > 0 ? thick : w0 })));
    tgt->push_back({ &gTube, mdl, mat, w1 / w0, 0, true });
}

// light state
float gLP[24], gLC[24];
int gNL = 0;
V3 dynLightPos = { 0, 0, 0 };
float dynLightK = 0.0f;

void selectLights(const vector<Fire>& fires, V3 focus)
{
    struct C { float d; int i; };
    vector<C> cs;
    for (size_t i = 0; i < fires.size(); i++)
    {
        if (!fires[i].light) continue;
        V3 d = fires[i].p - focus;
        cs.push_back({ dot(d, d), (int)i });
    }
    sort(cs.begin(), cs.end(), [](const C& a, const C& b) { return a.d < b.d; });
    gNL = 0;
    size_t n = min((size_t)7, cs.size());
    for (size_t k = 0; k < n; k++)
    {
        const Fire& f = fires[cs[k].i];
        float fl = 0.85f + 0.15f * sinf(gTime * 9.0f + f.seed * 7.0f) + 0.05f * sinf(gTime * 23.0f + f.seed * 3.0f);
        V3 p = f.p + V3{ 0, f.size * 0.8f, 0 };
        gLP[gNL * 3] = p.x; gLP[gNL * 3 + 1] = p.y; gLP[gNL * 3 + 2] = p.z;
        gLC[gNL * 3] = f.col.x * f.k * fl; gLC[gNL * 3 + 1] = f.col.y * f.k * fl; gLC[gNL * 3 + 2] = f.col.z * f.k * fl;
        gNL++;
    }
    if (dynLightK > 0.05f)
    {
        gLP[gNL * 3] = dynLightPos.x; gLP[gNL * 3 + 1] = dynLightPos.y; gLP[gNL * 3 + 2] = dynLightPos.z;
        gLC[gNL * 3] = 1.0f * dynLightK; gLC[gNL * 3 + 1] = 0.62f * dynLightK; gLC[gNL * 3 + 2] = 0.25f * dynLightK;
        gNL++;
    }
}

// ----------------------------------------------------------------------------
//  Camera
// ----------------------------------------------------------------------------
struct Cam { V3 target; float yaw, pitch, dist; bool free; } cam = { { 0, 1.9f, 0 }, 0.0f, 0.10f, 12.5f, false };
V3 camPos, camRight, camUp, camFwd;
M4 gView, gProj, gVP, gLVP;
float gAspect = 1.5f;
const float FOV = 0.84f;

void updateCamera(float shake)
{
    V3 dir = { sinf(cam.yaw) * cosf(cam.pitch), sinf(cam.pitch), cosf(cam.yaw) * cosf(cam.pitch) };
    camPos = cam.target + dir * cam.dist;
    if (shake > 0) camPos = camPos + V3{ sinf(gTime * 91.0f), cosf(gTime * 77.0f), sinf(gTime * 63.0f) } * shake;
    gView = lookAtM(camPos, cam.target, { 0, 1, 0 });
    gProj = perspectiveM(FOV, gAspect, 0.2f, 600.0f);
    gVP = mul(gProj, gView);
    camRight = { gView.m[0], gView.m[4], gView.m[8] };
    camUp = { gView.m[1], gView.m[5], gView.m[9] };
    camFwd = norm(cam.target - camPos);
}

bool projectNDC(V3 p, float& nx, float& ny)
{
    const float* m = gVP.m;
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (w <= 0.05f) return false;
    nx = x / w; ny = y / w;
    return true;
}

// ----------------------------------------------------------------------------
//  Look (lighting / sky) per scene
// ----------------------------------------------------------------------------
struct Look
{
    V3 sunDir, sunCol, fillDir, fillCol, skyAmb, gndAmb, fogCol; float fogDen;
    V3 hor, mid, top; float stars; int moon; V3 moonDir, glowDir, glowCol;
};
Look look;

void setLook(int mode)
{
    if (mode == 0)   // battle dusk
    {
        look.sunDir = norm({ 0.25f, 0.30f, -0.9f });
        look.sunCol = { 1.6f, 0.80f, 0.35f };
        look.fillDir = norm({ -0.3f, 0.5f, 0.8f });
        look.fillCol = { 0.30f, 0.24f, 0.40f };
        look.skyAmb = { 0.30f, 0.18f, 0.32f };
        look.gndAmb = { 0.17f, 0.085f, 0.07f };
        look.fogCol = { 0.45f, 0.20f, 0.17f };
        look.fogDen = 0.013f;
        look.hor = { 1.0f, 0.40f, 0.14f }; look.mid = { 0.32f, 0.11f, 0.27f }; look.top = { 0.04f, 0.03f, 0.14f };
        look.stars = 0.5f; look.moon = 0; look.moonDir = { -0.35f, 0.45f, -0.82f };
        look.glowDir = norm({ 0.35f, 0.1f, -1.0f }); look.glowCol = { 1.0f, 0.32f, 0.06f };
    }
    else   // night (intro + victory)
    {
        look.sunDir = norm({ -0.35f, 0.45f, -0.82f });
        look.sunCol = { 0.32f, 0.40f, 0.75f };
        look.fillDir = norm({ 0.2f, 0.4f, 0.9f });
        look.fillCol = { 0.14f, 0.12f, 0.22f };
        look.skyAmb = { 0.07f, 0.08f, 0.18f };
        look.gndAmb = { 0.06f, 0.035f, 0.06f };
        look.fogCol = { 0.05f, 0.04f, 0.12f };
        look.fogDen = 0.012f;
        look.hor = mode == 1 ? V3{ 0.20f, 0.10f, 0.18f } : V3{ 0.45f, 0.18f, 0.10f };
        look.mid = { 0.05f, 0.05f, 0.15f }; look.top = { 0.01f, 0.015f, 0.06f };
        look.stars = 1.2f; look.moon = 1; look.moonDir = { -0.35f, 0.45f, -0.82f };
        look.glowDir = norm({ 0.3f, 0.1f, -1.0f }); look.glowCol = mode == 1 ? V3{ 0.4f, 0.15f, 0.05f } : V3{ 1.0f, 0.3f, 0.06f };
    }
}

void applyLookUniforms()
{
    glUniform3f(L.sunDir, look.sunDir.x, look.sunDir.y, look.sunDir.z);
    glUniform3f(L.sunCol, look.sunCol.x, look.sunCol.y, look.sunCol.z);
    glUniform3f(L.fillDir, look.fillDir.x, look.fillDir.y, look.fillDir.z);
    glUniform3f(L.fillCol, look.fillCol.x, look.fillCol.y, look.fillCol.z);
    glUniform3f(L.skyAmb, look.skyAmb.x, look.skyAmb.y, look.skyAmb.z);
    glUniform3f(L.gndAmb, look.gndAmb.x, look.gndAmb.y, look.gndAmb.z);
    glUniform3f(L.fogCol, look.fogCol.x, look.fogCol.y, look.fogCol.z);
    glUniform1f(L.fogDen, look.fogDen);
}

// ----------------------------------------------------------------------------
//  Particles
// ----------------------------------------------------------------------------
struct Particle { V3 p, v; float life, maxLife, size, grow; V3 col; int kind; float seed; };
vector<Particle> parts;

void emit(int kind, V3 p, V3 v, float life, float size, V3 col, float grow = 0.0f)
{
    if (parts.size() > 5000) return;
    parts.push_back({ p, v, life, life, size, grow, col, kind, frand() * 10.0f });
}

void updateParticles(float dt)
{
    for (size_t i = 0; i < parts.size();)
    {
        Particle& p = parts[i];
        p.life -= dt;
        if (p.life <= 0) { parts[i] = parts.back(); parts.pop_back(); continue; }
        switch (p.kind)
        {
            case 0: p.v.y -= 9.0f * dt; break;                                       // spark
            case 1: p.v.y += 0.5f * dt; p.v.x += sinf(gTime * 2.0f + p.seed) * dt * 0.8f; break; // ember
            case 2: p.v = p.v * (1.0f - 0.7f * dt); break;                           // smoke
            case 3: p.v.y += 2.0f * dt; break;                                       // flame
            case 4: p.v.x += sinf(gTime * 1.5f + p.seed) * dt * 0.6f; p.v.z += cosf(gTime * 1.2f + p.seed) * dt * 0.6f; break; // petal
            case 5: p.v.y -= 3.2f * dt; p.v = p.v * (1.0f - 0.35f * dt); break;      // firework
        }
        p.p = p.p + p.v * dt;
        i++;
    }
}

void pushBillboard(vector<float>& v, V3 p, float s, V3 c, float a)
{
    V3 r = camRight * s, u = camUp * s;
    V3 q[4] = { p - r - u, p + r - u, p + r + u, p - r + u };
    float uv[4][2] = { {0,0},{1,0},{1,1},{0,1} };
    int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k < 6; k++)
    {
        int i = idx[k];
        float f[9] = { q[i].x, q[i].y, q[i].z, c.x, c.y, c.z, a, uv[i][0], uv[i][1] };
        v.insert(v.end(), f, f + 9);
    }
}

void pushStreak(vector<float>& v, V3 a, V3 b, float w, V3 c, float a0, float a1)
{
    V3 side = norm(cross(b - a, camFwd)) * w;
    V3 q[4] = { a - side, a + side, b + side, b - side };
    float al[4] = { a0, a0, a1, a1 };
    float uu[4] = { 0, 1, 1, 0 };
    int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k < 6; k++)
    {
        int i = idx[k];
        float f[9] = { q[i].x, q[i].y, q[i].z, c.x, c.y, c.z, al[i], uu[i], 0.5f };
        v.insert(v.end(), f, f + 9);
    }
}

GLuint partVAO = 0, partVBO = 0;

void drawParticleBatch(const vector<float>& v, bool additive)
{
    if (v.empty()) return;
    glBindVertexArray(partVAO);
    glBindBuffer(GL_ARRAY_BUFFER, partVBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 9));
}

void flameBillboards(vector<float>& add, const Fire& f)
{
    float s = f.size;
    float fl = 0.85f + 0.15f * sinf(gTime * 9.0f + f.seed * 7.0f);
    for (int k = 0; k < 4; k++)
    {
        float h = k * 0.28f * s;
        float sway = sinf(gTime * 5.0f + f.seed + k) * 0.07f * s * k;
        V3 c = lerp3({ 1.0f, 0.38f, 0.06f }, { 1.0f, 0.85f, 0.35f }, k / 3.0f);
        pushBillboard(add, f.p + V3{ sway, 0.25f * s + h * fl, 0 }, s * (0.60f - 0.11f * k) * (0.9f + 0.1f * fl), c, 0.75f - k * 0.1f);
    }
    pushBillboard(add, f.p + V3{ 0, 0.5f * s, 0 }, s * 3.2f, { 1.0f, 0.45f, 0.12f }, 0.10f * fl);
}

void renderParticles(const vector<Fire>& fires)
{
    vector<float> add, alp;
    for (const Fire& f : fires)
    {
        V3 d = f.p - camPos;
        if (dot(d, d) > 120.0f * 120.0f) continue;
        flameBillboards(add, f);
    }
    for (const V3& b : bulbs)
    {
        float tw = 0.75f + 0.25f * sinf(gTime * 3.0f + b.x * 2.0f);
        V3 c = lerp3({ 1.0f, 0.65f, 0.2f }, { 1.0f, 0.4f, 0.5f }, 0.5f + 0.5f * sinf(b.x * 3.0f));
        pushBillboard(add, b, 0.30f, c, 0.55f * tw);
    }
    for (const Particle& p : parts)
    {
        float t = 1.0f - p.life / p.maxLife;
        switch (p.kind)
        {
            case 0: pushStreak(add, p.p, p.p - p.v * 0.045f, p.size, p.col, 1.0f - t, 0.0f); break;
            case 1: pushBillboard(add, p.p, p.size, p.col, (1.0f - t) * (0.6f + 0.4f * sinf(gTime * 12.0f + p.seed))); break;
            case 2: pushBillboard(alp, p.p, p.size * (1.0f + p.grow * t), p.col, 0.45f * (1.0f - t)); break;
            case 3: pushBillboard(add, p.p, p.size * (1.0f - t * 0.5f), p.col, 0.85f * (1.0f - t)); break;
            case 4: pushBillboard(alp, p.p, p.size, p.col, 0.95f * (1.0f - t * t)); break;
            case 5:
                pushStreak(add, p.p, p.p - p.v * 0.11f, p.size, p.col, (1.0f - t * t) * 0.9f, 0.0f);
                pushBillboard(add, p.p, p.size * 2.2f, p.col, 0.5f * (1.0f - t));
                break;
        }
    }
    glUseProgram(progPart);
    glUniformMatrix4fv(partVPLoc, 1, GL_FALSE, gVP.m);
    glDepthMask(GL_FALSE);
    drawParticleBatch(alp, false);
    drawParticleBatch(add, true);
    glDepthMask(GL_TRUE);
}

void emitFireworks(float dt, V3 center, float spread, float h)
{
    static float acc = 0.0f;
    acc += dt;
    if (acc < 0.9f) return;
    acc = frange(0.0f, 0.5f);
    V3 c = { center.x + frange(-spread, spread), h + frange(-3, 6), center.z + frange(-spread, 0) - 6 };
    V3 pal[6] = { {1,0.8f,0.25f},{1,0.35f,0.45f},{0.4f,0.85f,1},{0.5f,1,0.55f},{1,1,1},{1,0.55f,0.15f} };
    V3 col = pal[rand() % 6];
    for (int i = 0; i < 70; i++)
    {
        V3 d = randDir();
        emit(5, c, d * frange(4.0f, 8.0f), frange(1.4f, 2.2f), 0.11f, col);
    }
    emit(2, c, { 0, 0, 0 }, 0.5f, 3.0f, { 1.0f, 0.9f, 0.7f }, 4.0f);
}

void emitFireSmoke(const vector<Fire>& fires, float dt)
{
    for (const Fire& f : fires)
    {
        if (frand() < dt * 6.0f * f.size)
            emit(1, f.p + V3{ frange(-0.2f, 0.2f), 0.6f * f.size, frange(-0.2f, 0.2f) }, { frange(-0.3f, 0.3f), frange(0.8f, 1.8f), frange(-0.3f, 0.3f) },
                 frange(1.2f, 2.5f), 0.05f, { 1.0f, 0.55f, 0.2f });
        if (f.size > 0.5f && frand() < dt * 2.0f * f.size)
            emit(2, f.p + V3{ 0, 1.2f * f.size, 0 }, { frange(-0.2f, 0.2f), frange(1.0f, 1.8f), frange(-0.2f, 0.2f) }, frange(3.0f, 5.0f), 0.7f * f.size, { 0.10f, 0.08f, 0.08f }, 3.0f);
    }
}

// ----------------------------------------------------------------------------
//  Battle world construction
// ----------------------------------------------------------------------------
Mat groundMat, rockMat, woodMat, steelMat, goldMat, stoneMat, sandMat, clothSaffron, clothDark;

void initMaterials()
{
    groundMat = mk(1.0f, 1.0f, 1.0f, 4, 0.12f);
    rockMat = mk(1.25f, 1.15f, 1.1f, 4, 0.15f);
    woodMat = mk(0.30f, 0.17f, 0.09f, 6, 0.1f);
    steelMat = mk(0.55f, 0.57f, 0.62f, 3, 0.9f);
    goldMat = mk(1.0f, 0.76f, 0.30f, 3, 1.0f);
    stoneMat = mk(0.55f, 0.42f, 0.34f, 5, 0.1f, 0, 1.0f);
    sandMat = mk(0.72f, 0.50f, 0.34f, 5, 0.08f, 0, 0.0f);
    clothSaffron = mk(0.95f, 0.45f, 0.08f, 2, 0.1f);
    clothDark = mk(0.35f, 0.04f, 0.05f, 2, 0.1f);
}

void addBrazier(V3 p, float size, float k)
{
    for (int i = 0; i < 3; i++)
    {
        float a = i * 2.094f + 0.5f;
        addLimbProp(p + V3{ cosf(a) * 0.35f, 0, sinf(a) * 0.35f }, p + V3{ 0, 1.1f, 0 }, 0.04f, 0.03f, steelMat);
    }
    addProp(&gSphere, p + V3{ 0, 1.15f, 0 }, { 0.38f, 0.16f, 0.38f }, ident(), steelMat);
    battleFires.push_back({ p + V3{ 0, 1.2f, 0 }, size, frange(0, 10), { 1.0f, 0.55f, 0.2f }, k, true });
}

void buildBattle()
{
    tgt = &battleProps;
    srand(7);

    // rocks
    for (int i = 0; i < 90; i++)
    {
        float x = frange(-70, 70), z = frange(-34, 28);
        if (fabsf(x) < 9 && fabsf(z) < 7) continue;
        float s = frange(0.3f, 1.6f);
        addProp(&gSphere, { x, terrainH(x, z) + s * 0.25f, z }, { s * 1.3f, s * 0.8f, s }, rotY(frange(0, 6)), rockMat);
    }
    // dead trees
    for (int i = 0; i < 20; i++)
    {
        float x = frange(-65, 65), z = frange(-30, -8);
        if (fabsf(x) < 12) continue;
        float y0 = terrainH(x, z), h = frange(3, 5.5f), lean = frange(-0.8f, 0.8f);
        V3 base = { x, y0 - 0.3f, z }, top = { x + lean, y0 + h, z + frange(-0.5f, 0.5f) };
        addLimbProp(base, top, 0.24f, 0.07f, woodMat);
        for (int b = 0; b < 3; b++)
        {
            V3 s0 = lerp3(base, top, 0.45f + 0.18f * b);
            V3 e = s0 + V3{ frange(-1.6f, 1.6f), frange(0.6f, 1.4f), frange(-1.6f, 1.6f) };
            addLimbProp(s0, e, 0.07f, 0.02f, woodMat);
        }
    }
    // planted spears + pennants
    for (int i = 0; i < 40; i++)
    {
        float x = frange(-40, 40), z = frange(-12, 14);
        if (fabsf(x) < 8 && fabsf(z) < 6) continue;
        float y0 = terrainH(x, z);
        V3 a = { x, y0 - 0.2f, z }, b = a + V3{ frange(-0.5f, 0.5f), 2.4f, frange(-0.4f, 0.4f) };
        addLimbProp(a, b, 0.025f, 0.02f, woodMat);
        addLimbProp(b, b + V3{ 0, 0.3f, 0 }, 0.04f, 0.0f, steelMat);
        addProp(&gCloth, b - V3{ 0, 0.2f, 0 }, { 0.55f, 0.25f, 1 }, rotY(frange(0, 6)), (i % 2) ? clothSaffron : clothDark, -1, 0.08f);
    }
    // broken chariots
    for (int i = 0; i < 6; i++)
    {
        float x = frange(-35, 35), z = frange(-9, 12);
        if (fabsf(x) < 10) x += 14 * (x < 0 ? -1 : 1);
        float y0 = terrainH(x, z);
        float yw = frange(0, 6);
        addProp(&gBox, { x, y0 + 0.5f, z }, { 2.4f, 0.3f, 1.3f }, mul(rotY(yw), rotZ(frange(-0.3f, 0.3f))), woodMat);
        addProp(&gTorusFat, { x + 0.3f, y0 + 0.65f, z + 0.9f }, { 0.7f, 0.7f, 0.7f }, mul(rotY(yw), rotX(PI / 2)), woodMat);
        addProp(&gTorusFat, { x - 0.3f, y0 + 0.2f, z - 0.9f }, { 0.7f, 0.7f, 0.7f }, mul(rotY(yw), rotX(1.2f)), woodMat);
        addLimbProp({ x, y0 + 0.6f, z }, { x + 2.8f * cosf(yw), y0 + 0.9f, z + 2.8f * sinf(yw) }, 0.06f, 0.04f, woodMat);
        battleFires.push_back({ { x, y0 + 0.5f, z }, 0.9f, frange(0, 10), { 1.0f, 0.5f, 0.15f }, 3.0f, true });
    }
    // fallen shields
    for (int i = 0; i < 14; i++)
    {
        float x = frange(-30, 30), z = frange(-6, 12);
        float y0 = terrainH(x, z);
        addProp(&gTube, { x, y0 + 0.02f, z }, { 0.55f, 0.06f, 0.55f }, rotX(frange(-0.15f, 0.15f)), i % 2 ? goldMat : steelMat);
    }
    // braziers around the arena
    addBrazier({ -7, terrainH(-7, 4), 4 }, 0.9f, 7.0f);
    addBrazier({ 7, terrainH(7, 4), 4 }, 0.9f, 7.0f);
    addBrazier({ -9, terrainH(-9, -3), -3 }, 0.9f, 6.0f);
    addBrazier({ 9, terrainH(9, -3), -3 }, 0.9f, 6.0f);
    addBrazier({ 0, terrainH(0, -6), -6 }, 1.1f, 6.0f);
    addBrazier({ -2, terrainH(-2, 7), 7 }, 0.8f, 5.0f);

    // far mountains
    for (int i = 0; i < 12; i++)
        addProp(&gSphere, { -110.0f + i * 20.0f + frange(-5, 5), -2.0f, frange(-100, -80) }, { frange(22, 34), frange(10, 20), frange(18, 26) },
                ident(), mk(0.55f, 0.45f, 0.52f, 4, 0.05f), -1, 0, false);

    // ---- Lanka fortress -------------------------------------------------
    {
        float zc = -30.0f;
        Mat wall = mk(0.62f, 0.46f, 0.36f, 5, 0.1f, 0, 0.8f);
        Mat roof = mk(0.55f, 0.12f, 0.10f, 2, 0.2f);
        addProp(&gBox, { 17, 3.5f, zc }, { 62, 11, 2.6f }, ident(), wall, -1, 0, false);
        for (int i = 0; i < 38; i++)
            addProp(&gBox, { -12.0f + i * 1.65f, 9.6f, zc + 0.9f }, { 0.95f, 1.2f, 0.7f }, ident(), wall, -1, 0, false);
        float tx[5] = { -12, 4, 17, 30, 46 };
        for (int i = 0; i < 5; i++)
        {
            float x = tx[i];
            addLimbProp({ x, -2, zc + 1 }, { x, 14, zc + 1 }, 3.2f, 3.0f, wall);
            addLimbProp({ x, 14, zc + 1 }, { x, 19.5f, zc + 1 }, 3.8f, 0.0f, roof);
            addProp(&gSphere, { x, 19.8f, zc + 1 }, { 0.5f, 0.5f, 0.5f }, ident(), goldMat, -1, 0, false);
            for (int w = 0; w < 4; w++)
                addProp(&gBox, { x, 4.0f + w * 2.6f, zc + 4.1f }, { 0.5f, 1.1f, 0.2f }, ident(), mk(1.0f, 0.55f, 0.15f, 7, 0, 2.2f), -1, 0, false);
        }
        // gate glow
        addProp(&gBox, { 17, 3.0f, zc + 1.4f }, { 5.0f, 6.5f, 0.3f }, ident(), mk(1.0f, 0.45f, 0.1f, 7, 0, 2.5f), -1, 0, false);
        // palace behind wall
        float pz = zc - 9.0f;
        for (int k = 0; k < 5; k++)
        {
            float w = 20.0f - k * 3.2f;
            addProp(&gBox, { 17, 4.0f + k * 4.4f, pz }, { w, 5.0f, w * 0.6f }, ident(), wall, -1, 0, false);
            for (int c = 0; c < 6; c++)
                addProp(&gBox, { 17.0f - w * 0.4f + c * (w * 0.16f), 4.0f + k * 4.4f, pz + w * 0.3f + 0.1f }, { 0.7f, 1.8f, 0.2f }, ident(), mk(1.0f, 0.6f, 0.2f, 7, 0, 2.0f), -1, 0, false);
            addProp(&gBox, { 17, 6.6f + k * 4.4f, pz }, { w + 0.8f, 0.4f, w * 0.6f + 0.8f }, ident(), goldMat, -1, 0, false);
        }
        addProp(&gSphere, { 17, 27, pz }, { 5.0f, 3.2f, 5.0f }, ident(), goldMat, -1, 0, false);
        addLimbProp({ 17, 29, pz }, { 17, 36, pz }, 0.8f, 0.0f, goldMat);
        addProp(&gSphere, { 5, 22, pz }, { 2.6f, 2.0f, 2.6f }, ident(), goldMat, -1, 0, false);
        addProp(&gSphere, { 29, 22, pz }, { 2.6f, 2.0f, 2.6f }, ident(), goldMat, -1, 0, false);
        // burning
        for (int i = 0; i < 7; i++)
            battleFires.push_back({ { -10.0f + i * 9.0f, 10.0f, zc + 0.5f }, 2.6f, frange(0, 10), { 1.0f, 0.4f, 0.1f }, 6.0f, true });
        battleFires.push_back({ { 17, 20, pz }, 4.0f, 3.0f, { 1.0f, 0.4f, 0.1f }, 8.0f, true });
        battleFires.push_back({ { 6, 15, pz }, 3.0f, 5.0f, { 1.0f, 0.4f, 0.1f }, 8.0f, true });
    }

    // ---- Rama's camp (west) ----------------------------------------------
    for (int i = 0; i < 7; i++)
    {
        float x = -42.0f + i * 5.0f, z = frange(-14, -8);
        float y0 = terrainH(x, z);
        addProp(&gBox, { x, y0 + 0.9f, z }, { 3.0f, 1.8f, 3.0f }, ident(), mk(0.85f, 0.75f, 0.55f, 2, 0.05f));
        addLimbProp({ x, y0 + 1.8f, z }, { x, y0 + 4.4f, z }, 2.3f, 0.0f, mk(0.9f, 0.5f, 0.12f, 2, 0.05f));
    }
    for (int i = 0; i < 9; i++)
    {
        float x = -46.0f + i * 5.5f, z = frange(-6, -3);
        float y0 = terrainH(x, z);
        addLimbProp({ x, y0, z }, { x, y0 + 8.0f, z }, 0.09f, 0.06f, woodMat);
        addProp(&gCloth, { x, y0 + 7.4f, z }, { 2.4f, 1.6f, 1 }, rotY(0.1f), clothSaffron, -1, 0.35f);
    }
    for (int i = 0; i < 4; i++)
    {
        float x = -34.0f + i * 7.0f, z = frange(-2, 4);
        battleFires.push_back({ { x, terrainH(x, z) + 0.3f, z }, 0.8f, frange(0, 10), { 1.0f, 0.55f, 0.2f }, 5.0f, true });
    }
    // Ravana's banners (east)
    for (int i = 0; i < 9; i++)
    {
        float x = 12.0f + i * 5.5f, z = frange(-9, -4);
        float y0 = terrainH(x, z);
        addLimbProp({ x, y0, z }, { x, y0 + 8.0f, z }, 0.09f, 0.06f, steelMat);
        addProp(&gCloth, { x, y0 + 7.4f, z }, { 2.4f, 1.6f, 1 }, rotY(0.1f), clothDark, -1, 0.35f);
    }
    for (int i = 0; i < 5; i++)
    {
        float x = 14.0f + i * 7.0f, z = frange(-2, 6);
        battleFires.push_back({ { x, terrainH(x, z) + 0.3f, z }, 0.9f, frange(0, 10), { 1.0f, 0.4f, 0.15f }, 5.0f, true });
    }

    // soldiers
    for (int i = 0; i < 22; i++)
    {
        soldiers.push_back({ { -10.0f - (i % 11) * 2.2f, 0, -7.0f - (i / 11) * 2.8f }, 1.2f, 0 });
        soldiers.push_back({ { 10.0f + (i % 11) * 2.2f, 0, -7.0f - (i / 11) * 2.8f }, -1.2f, 1 });
    }
    for (Sol& s : soldiers) s.pos.y = terrainH(s.pos.x, s.pos.z);
}

void buildVictory()
{
    tgt = &victoryProps;
    Mat clay = mk(0.72f, 0.34f, 0.12f, 0, 0.2f);
    for (int i = 0; i < 20; i++)
    {
        float a = 2 * PI * i / 20;
        V3 p = { cosf(a) * 3.6f, 0, sinf(a) * 3.6f };
        p.y = terrainH(p.x, p.z);
        addProp(&gSphere, p + V3{ 0, 0.06f, 0 }, { 0.16f, 0.07f, 0.16f }, ident(), clay);
        victoryFires.push_back({ p + V3{ 0, 0.12f, 0 }, 0.22f, frange(0, 10), { 1.0f, 0.6f, 0.2f }, 2.5f, true });
    }
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 9; i++)
        {
            V3 p = { (r ? 2.2f : -2.2f), 0, 4.5f + i * 1.3f };
            p.y = terrainH(p.x, p.z);
            addProp(&gSphere, p + V3{ 0, 0.06f, 0 }, { 0.16f, 0.07f, 0.16f }, ident(), clay);
            victoryFires.push_back({ p + V3{ 0, 0.12f, 0 }, 0.22f, frange(0, 10), { 1.0f, 0.6f, 0.2f }, 2.0f, i < 3 });
        }
}

// ----------------------------------------------------------------------------
//  Intro world: Ayodhya palace at night
// ----------------------------------------------------------------------------
void buildIntro()
{
    tgt = &introProps;
    srand(11);
    Mat sand = mk(0.78f, 0.52f, 0.36f, 5, 0.08f, 0, 0.0f);
    Mat brick = mk(0.80f, 0.55f, 0.40f, 5, 0.1f, 0, 1.0f);
    Mat floorM = mk(0.45f, 0.36f, 0.32f, 5, 0.25f, 0, 1.0f);
    Mat clay = mk(0.72f, 0.34f, 0.12f, 0, 0.2f);
    Mat glowWin = mk(1.0f, 0.62f, 0.2f, 7, 0, 2.4f);

    addProp(&gQuad, { 0, 0, 0 }, { 60, 1, 60 }, ident(), floorM, -1, 0, false);
    addProp(&gQuad, { 0, 0.03f, 6 }, { 4.6f, 1, 4.6f }, ident(), mk(1, 1, 1, 8, 0.1f), -1, 0, false);

    // platforms
    addProp(&gBox, { 0, 0.3f, -7.5f }, { 26, 0.6f, 12 }, ident(), brick);
    addProp(&gBox, { 0, 0.9f, -8.5f }, { 22, 0.6f, 9.5f }, ident(), brick);
    addProp(&gBox, { 0, 1.5f, -9.5f }, { 19, 0.6f, 7.5f }, ident(), brick);

    // hall
    addProp(&gBox, { 0, 4.0f, -10.5f }, { 15, 4.4f, 5.5f }, ident(), sand);
    for (int i = 0; i < 9; i++)
    {
        float x = -6.8f + i * 1.7f;
        addLimbProp({ x, 1.8f, -7.6f }, { x, 6.2f, -7.6f }, 0.34f, 0.30f, brick);
        addProp(&gBox, { x, 6.3f, -7.6f }, { 0.9f, 0.3f, 0.9f }, ident(), brick);
        addProp(&gTorus, { x, 2.0f, -7.6f }, { 0.4f, 0.4f, 0.4f }, ident(), goldMat);
    }
    for (int i = 0; i < 8; i++)
        addProp(&gBox, { -6.0f + i * 1.7f, 3.9f, -7.9f }, { 0.9f, 2.5f, 0.15f }, ident(), glowWin);
    addProp(&gBox, { 0, 6.6f, -9.5f }, { 16, 0.5f, 7.0f }, ident(), goldMat);
    addProp(&gBox, { 0, 8.3f, -10.5f }, { 10, 3.0f, 4.2f }, ident(), sand);
    for (int i = 0; i < 5; i++)
        addProp(&gBox, { -3.6f + i * 1.8f, 8.2f, -8.3f }, { 0.8f, 1.8f, 0.15f }, ident(), glowWin);
    addProp(&gBox, { 0, 9.95f, -10.5f }, { 11, 0.35f, 5.0f }, ident(), goldMat);

    // shikhara
    float y = 10.1f, R = 3.2f;
    for (int k = 0; k < 7; k++)
    {
        float R1 = R - 0.38f;
        addLimbProp({ 0, y, -10.5f }, { 0, y + 1.1f, -10.5f }, R, R1, mk(0.85f, 0.58f, 0.40f, 5, 0.1f, 0, 0.0f));
        addProp(&gTorus, { 0, y + 0.02f, -10.5f }, { R, R, R }, ident(), goldMat);
        y += 1.1f; R = R1;
    }
    addProp(&gSphere, { 0, y + 0.2f, -10.5f }, { 1.0f, 0.5f, 1.0f }, ident(), goldMat);
    addProp(&gSphere, { 0, y + 0.9f, -10.5f }, { 0.45f, 0.45f, 0.45f }, ident(), goldMat);
    addLimbProp({ 0, y + 1.1f, -10.5f }, { 0, y + 2.8f, -10.5f }, 0.2f, 0.0f, goldMat);
    addLimbProp({ 0, y + 2.6f, -10.5f }, { 0, y + 5.0f, -10.5f }, 0.04f, 0.04f, goldMat);
    addProp(&gCloth, { 0, y + 4.6f, -10.5f }, { 1.5f, 0.9f, 1 }, ident(), clothSaffron, -1, 0.25f);

    // side towers
    for (int s = -1; s <= 1; s += 2)
    {
        float x = s * 11.5f; float yy = 1.8f, rr = 1.9f;
        addLimbProp({ x, yy, -10.5f }, { x, yy + 5.5f, -10.5f }, rr, rr, sand);
        yy += 5.5f;
        for (int k = 0; k < 4; k++)
        {
            addLimbProp({ x, yy, -10.5f }, { x, yy + 1.0f, -10.5f }, rr, rr - 0.35f, mk(0.85f, 0.58f, 0.40f, 5, 0.1f, 0, 0.0f));
            addProp(&gTorus, { x, yy + 0.02f, -10.5f }, { rr, rr, rr }, ident(), goldMat);
            yy += 1.0f; rr -= 0.35f;
        }
        addProp(&gSphere, { x, yy + 0.2f, -10.5f }, { 0.7f, 0.4f, 0.7f }, ident(), goldMat);
        addLimbProp({ x, yy + 0.4f, -10.5f }, { x, yy + 2.0f, -10.5f }, 0.13f, 0.0f, goldMat);
        for (int w = 0; w < 3; w++)
            addProp(&gBox, { x, 4.0f + w * 1.8f, -8.5f }, { 0.5f, 1.0f, 0.15f }, ident(), glowWin);
    }
    // chhatris
    for (int s = -1; s <= 1; s += 2)
    {
        float x = s * 7.0f;
        for (int c = 0; c < 4; c++)
            addLimbProp({ x + ((c & 1) ? 0.6f : -0.6f), 6.8f, -8.2f + ((c & 2) ? 0.6f : -0.6f) }, { x + ((c & 1) ? 0.6f : -0.6f), 8.4f, -8.2f + ((c & 2) ? 0.6f : -0.6f) }, 0.1f, 0.1f, brick);
        addProp(&gSphere, { x, 8.5f, -8.2f }, { 1.0f, 0.7f, 1.0f }, ident(), goldMat);
    }

    // diyas on platform edges + path
    auto diya = [&](V3 p, float size, bool light)
    {
        addProp(&gSphere, p + V3{ 0, 0.06f, 0 }, { 0.16f, 0.07f, 0.16f }, ident(), clay);
        introFires.push_back({ p + V3{ 0, 0.12f, 0 }, size, frange(0, 10), { 1.0f, 0.6f, 0.2f }, 2.6f, light });
    };
    for (int i = 0; i < 22; i++) diya({ -11.0f + i * 1.05f, 0.62f, -1.4f }, 0.22f, i % 4 == 0);
    for (int i = 0; i < 20; i++) diya({ -10.0f + i * 1.05f, 1.22f, -3.9f }, 0.22f, i % 4 == 2);
    for (int i = 0; i < 18; i++) diya({ -9.0f + i * 1.05f, 1.82f, -6.0f }, 0.22f, i % 4 == 1);
    for (int i = 0; i < 12; i++)
    {
        diya({ -3.2f, 0.05f, 12.0f - i * 1.1f }, 0.22f, i % 3 == 0);
        diya({ 3.2f, 0.05f, 12.0f - i * 1.1f }, 0.22f, i % 3 == 1);
    }
    for (int i = 0; i < 16; i++)
    {
        float a = 2 * PI * i / 16;
        diya({ cosf(a) * 5.4f, 0.05f, 6 + sinf(a) * 5.4f }, 0.22f, i % 4 == 0);
    }
    // string lights
    for (int s = 0; s < 2; s++)
        for (int i = 0; i <= 24; i++)
        {
            float t = i / 24.0f;
            float x = -7.0f + 14.0f * t;
            float yy = (s ? 5.0f : 6.0f) - 0.5f * 4 * t * (1 - t) * 2.0f;
            bulbs.push_back({ x, yy, -7.0f + 0.01f * s });
        }
}

// ----------------------------------------------------------------------------
//  Characters
// ----------------------------------------------------------------------------
V3 gHeadHalo = { 0, -100, 0 };
V3 gRamaBowHandW, gRamaAimW, gRamaPos = { -3.8f, 0, 0 };
V3 gRavPos = { 3.8f, 0, 0 };
const float RAMA_YAW = 0.32f, RAV_YAW = -0.6f, RAV_SCALE = 1.45f;
float gRavanaSink = 0.0f;
float gLaughTimer = 0.0f; 
float gLaughDur   = 0.0f;   
float gLaughAmt   = 0.0f;   
V3 ravHeadLocal(int i)
{
    int row = i / 5, col = i % 5;
    float x = (col - 2) * (row == 0 ? 0.27f : 0.31f);
    if (row == 0) return { x, 2.18f, -0.10f - x * x * 0.3f };
    return { x, 1.88f, 0.05f - x * x * 0.35f };
}
V3 ravToWorld(V3 l) { return gRavPos + rotYv(l * RAV_SCALE, RAV_YAW) + V3{ 0, -gRavanaSink * 3.2f, 0 }; }
V3 ramaToWorld(V3 l) { return gRamaPos + rotYv(l, RAMA_YAW); }
V3 ramaToLocal(V3 w) { return rotYv(w - gRamaPos, -RAMA_YAW); }

bool headVisible(int i)
{
    if (headDefeated[i]) return false;
    if (i == currentEmotion && gameState == EXPLODING && explosionAnimProgress > 0.12f) return false;
    return true;
}

void drawHand(V3 p, const Mat& skin, float s = 1.0f)
{
    drawP(gSphere, p, { 0.045f * s, 0.05f * s, 0.035f * s }, skin);
    drawP(gSphere, p + V3{ 0.03f * s, 0.015f, 0.02f }, { 0.016f * s, 0.03f * s, 0.016f * s }, skin);
}

void drawLeg(V3 hip, V3 ankle, float r0, float r1, const Mat& skin, const Mat& cover)
{
    V3 e;
    V3 knee = ik2(hip, ankle, 0.46f, 0.46f, { 0, 0.1f, 1 }, e);
    drawLimb(hip, knee, r0, r1, cover);
    drawLimb(knee, e, r1, r1 * 0.65f, skin);
    drawP(gSphere, knee, { r1 * 1.05f, r1 * 1.05f, r1 * 1.05f }, skin);
    drawP(gSphere, e + V3{ 0, -0.03f, 0.07f }, { r1 * 0.9f, 0.04f, 0.13f }, skin);
}

void drawBow(V3 center, V3 d, V3 up, bool strung, V3 nock, const Mat& wood, const Mat& gold)
{
    V3 u = norm(up - d * dot(up, d));
    V3 prev = center - u * 0.82f - d * 0.24f;
    for (int i = 1; i <= 14; i++)
    {
        float s = -1.0f + 2.0f * i / 14.0f;
        V3 p = center + u * (s * 0.82f) - d * (0.24f * s * s);
        float w = 0.026f * (1.0f - 0.45f * fabsf(s));
        drawLimb(prev, p, w, w * 0.95f, wood);
        prev = p;
    }
    drawLimb(center - u * 0.09f, center + u * 0.09f, 0.032f, 0.032f, mk(0.12f, 0.06f, 0.03f, 2, 0.1f));
    V3 tT = center + u * 0.82f - d * 0.24f, tB = center - u * 0.82f - d * 0.24f;
    drawP(gSphere, tT, { 0.02f, 0.02f, 0.02f }, gold);
    drawP(gSphere, tB, { 0.02f, 0.02f, 0.02f }, gold);
    Mat str = mk(0.9f, 0.85f, 0.7f, 0, 0.1f);
    if (strung) { drawLimb(tT, nock, 0.004f, 0.004f, str); drawLimb(nock, tB, 0.004f, 0.004f, str); }
    else drawLimb(tT, tB, 0.004f, 0.004f, str);
}

void drawArrowShape(V3 tail, V3 dir, float len)
{
    Mat shaft = mk(0.55f, 0.36f, 0.16f, 6, 0.1f), fl = mk(0.9f, 0.9f, 0.85f, 2, 0.1f);
    V3 tip = tail + dir * len;
    drawLimb(tail, tip, 0.008f, 0.008f, shaft);
    drawLimb(tip, tip + dir * 0.08f, 0.022f, 0.0f, steelMat);
    V3 s1 = norm(cross(dir, { 0, 1, 0 }));
    V3 s2 = cross(dir, s1);
    for (int k = 0; k < 3; k++)
    {
        float a = k * 2.094f;
        V3 o = s1 * cosf(a) + s2 * sinf(a);
        drawLimb(tail + dir * 0.02f, tail + dir * 0.14f + o * 0.04f, 0.003f, 0.0f, fl, 0.018f);
    }
}

void drawHeadRama(V3 pos, float yaw, float pitch, const Mat& skin)
{
    M4 saved = gBase;
    gBase = mul(saved, mul(translateM(pos), mul(rotY(yaw), rotX(pitch))));
    Mat hair = mk(0.05f, 0.03f, 0.025f, 2, 0.35f), dark = mk(0.04f, 0.03f, 0.03f, 0, 0.1f), white = mk(0.95f, 0.95f, 0.92f, 0, 0.5f);
    Mat lip = mk(0.45f, 0.17f, 0.15f, 1, 0.3f);
    M4 rbL = rotZ(0.12f), rbR = rotZ(-0.12f);
    drawP(gSphere, { 0, 0.0f, 0 }, { 0.095f, 0.115f, 0.105f }, skin);
    drawP(gSphere, { 0, -0.075f, 0.02f }, { 0.068f, 0.072f, 0.082f }, skin);
    drawP(gSphere, { -0.055f, -0.04f, 0.06f }, { 0.04f, 0.04f, 0.04f }, skin);
    drawP(gSphere, { 0.055f, -0.04f, 0.06f }, { 0.04f, 0.04f, 0.04f }, skin);
    drawP(gSphere, { 0, -0.015f, 0.105f }, { 0.017f, 0.034f, 0.03f }, skin);
    drawP(gSphere, { 0, -0.088f, 0.085f }, { 0.034f, 0.009f, 0.02f }, lip);
    for (int s = -1; s <= 1; s += 2)
    {
        float x = s * 0.04f;
        drawP(gSphere, { x, 0.025f, 0.09f }, { 0.022f, 0.013f, 0.01f }, white);
        drawP(gSphere, { x, 0.025f, 0.097f }, { 0.011f, 0.011f, 0.006f }, dark);
        drawP(gBox, { x, 0.058f, 0.095f }, { 0.048f, 0.008f, 0.012f }, hair, s < 0 ? &rbL : &rbR);
        drawP(gSphere, { s * 0.098f, 0.0f, 0.0f }, { 0.012f, 0.034f, 0.022f }, skin);
        drawRing({ s * 0.1f, -0.045f, 0 }, { 1, 0, 0 }, 0.016f, goldMat);
    }
    drawP(gSphere, { 0, 0.04f, -0.025f }, { 0.100f, 0.100f, 0.105f }, hair);
    drawP(gSphere, { 0, 0.15f, -0.03f }, { 0.05f, 0.055f, 0.05f }, hair);
    drawRing({ 0, 0.11f, -0.03f }, { 0, 1, 0 }, 0.05f, goldMat);
    // crown
    drawLimb({ 0, 0.075f, 0 }, { 0, 0.155f, 0 }, 0.105f, 0.075f, goldMat);
    for (int k = 0; k < 7; k++)
    {
        float a = -1.3f + 2.6f * k / 6.0f;
        V3 b = { sinf(a) * 0.098f, 0.15f, cosf(a) * 0.098f };
        drawLimb(b, b + V3{ 0, 0.06f + 0.03f * (1.0f - fabsf(a) / 1.3f), 0 }, 0.016f, 0.0f, goldMat);
    }
    drawP(gSphere, { 0, 0.105f, 0.104f }, { 0.016f, 0.016f, 0.012f }, mk(0.9f, 0.05f, 0.1f, 3, 1.0f));
    drawP(gBox, { 0, 0.07f, 0.103f }, { 0.006f, 0.04f, 0.006f }, mk(0.85f, 0.1f, 0.1f, 0, 0.1f));
    gBase = saved;
}

void drawRama(float time, bool victory, V3 targetW)
{
    float yaw = RAMA_YAW;
    gRamaPos.y = terrainH(gRamaPos.x, gRamaPos.z);
    gBase = mul(translateM(gRamaPos), rotY(yaw));

    Mat skin = mk(0.38f, 0.26f, 0.20f, 1, 0.35f);   // change to (0.22,0.30,0.55) for the traditional blue complexion
    Mat dhoti = mk(0.97f, 0.74f, 0.20f, 2, 0.1f);
    Mat sash = mk(0.92f, 0.38f, 0.08f, 2, 0.1f);
    float br = sinf(time * 1.7f) * 0.008f;

    // legs
    V3 hipL = { 0.10f, 0.93f, 0 }, hipR = { -0.10f, 0.93f, 0 };
    V3 ankL = { 0.30f, 0.08f, 0.02f }, ankR = { -0.28f, 0.08f, -0.02f };
    drawLeg(hipL, ankL, 0.10f, 0.055f, skin, dhoti);
    drawLeg(hipR, ankR, 0.10f, 0.055f, skin, dhoti);
    // waist cloth + hanging pleats
    drawLimb({ 0, 1.02f, 0 }, { 0, 0.80f, 0 }, 0.21f, 0.25f, dhoti);
    M4 hang = mul(rotZ(-PI / 2), ident());
    drawP(gCloth, { 0.0f, 0.95f, 0.16f }, { 0.60f, 0.30f, 1 }, dhoti, &hang, 0.03f);
    drawP(gCloth, { 0.0f, 0.95f, 0.17f }, { 0.50f, 0.22f, 1 }, sash, &hang, 0.04f);
    drawP(gBox, { 0, 1.03f, 0 }, { 0.40f, 0.05f, 0.27f }, goldMat);
    drawP(gSphere, { 0, 1.03f, 0.14f }, { 0.03f, 0.03f, 0.02f }, mk(0.9f, 0.05f, 0.1f, 3, 1.0f));

    // torso
    drawP(gSphere, { 0, 1.07f + br, 0 }, { 0.17f, 0.17f, 0.12f }, skin);
    drawP(gSphere, { 0, 1.33f + br, 0 }, { 0.22f, 0.24f, 0.14f }, skin);
    drawP(gSphere, { 0.10f, 1.38f + br, 0.08f }, { 0.11f, 0.08f, 0.07f }, skin);
    drawP(gSphere, { -0.10f, 1.38f + br, 0.08f }, { 0.11f, 0.08f, 0.07f }, skin);
    drawLimb({ 0, 1.48f, 0 }, { 0, 1.64f, 0.015f }, 0.058f, 0.05f, skin);
    drawP(gSphere, { 0.22f, 1.47f + br, 0 }, { 0.08f, 0.08f, 0.08f }, skin);
    drawP(gSphere, { -0.22f, 1.47f + br, 0 }, { 0.08f, 0.08f, 0.08f }, skin);
    // sash, necklace
    drawLimb({ -0.23f, 1.53f, 0.03f }, { 0.12f, 1.05f, 0.12f }, 0.04f, 0.04f, sash, 0.016f);
    drawRing({ 0, 1.5f, 0.02f }, { 0, 1, 0.5f }, 0.14f, goldMat);
    drawRing({ 0, 1.45f, 0.03f }, { 0, 1, 0.6f }, 0.12f, mk(1.0f, 0.4f, 0.1f, 2, 0.1f), true);
    drawP(gSphere, { 0, 1.33f, 0.14f }, { 0.025f, 0.03f, 0.015f }, mk(0.2f, 0.7f, 0.9f, 3, 1.0f));
    // quiver
    drawLimb({ -0.13f, 1.0f, -0.16f }, { -0.06f, 1.72f, -0.14f }, 0.06f, 0.055f, mk(0.35f, 0.17f, 0.08f, 6, 0.1f));
    for (int k = 0; k < 4; k++)
        drawLimb({ -0.09f + k * 0.015f, 1.72f, -0.14f }, { -0.07f + k * 0.015f, 1.95f, -0.14f }, 0.007f, 0.007f, mk(0.55f, 0.36f, 0.16f, 6, 0.1f));

    V3 shL = { 0.21f, 1.46f + br, 0 }, shR = { -0.21f, 1.46f + br, 0 };
    V3 handL, handR, elbL, elbR, e;

    if (!victory)
    {
        V3 tl = ramaToLocal(targetW);
        V3 dL = norm(tl - shL);
        bool drawn = (gameState == WAITING);
        V3 bowHand = shL + dL * 0.55f;
        V3 nock = drawn ? bowHand - dL * 0.66f : bowHand - dL * 0.28f;
        nock.y += sinf(time * 7.0f) * 0.0015f;
        handL = bowHand;
        elbL = ik2(shL, handL, 0.30f, 0.27f, { 0, -0.4f, -0.5f }, e);
        handR = nock;
        elbR = ik2(shR, handR, 0.30f, 0.27f, dL * -1.0f + V3{ 0, 0.5f, -0.3f }, e);
        V3 headDir = norm(tl - V3{ 0, 1.7f, 0 });
        float hy = atan2f(headDir.x, headDir.z);
        float hp = -asinf(clamp01(fabsf(headDir.y)) * (headDir.y < 0 ? -1.0f : 1.0f)) * 0.7f;
        // draw
        drawLimb(shL, elbL, 0.052f, 0.042f, skin);
        drawLimb(elbL, handL, 0.042f, 0.032f, skin);
        drawHand(handL, skin);
        drawLimb(shR, elbR, 0.050f, 0.040f, skin);
        drawLimb(elbR, handR, 0.040f, 0.030f, skin);
        drawHand(handR, skin);
        drawRing(lerp3(shL, elbL, 0.5f), elbL - shL, 0.058f, goldMat);
        drawRing(lerp3(shR, elbR, 0.5f), elbR - shR, 0.056f, goldMat);
        drawBow(bowHand, dL, { 0, 1, 0 }, drawn, nock, mk(0.45f, 0.24f, 0.08f, 6, 0.3f), goldMat);
        if (drawn) drawArrowShape(nock, dL, 0.95f);
        drawHeadRama({ 0, 1.70f + br, 0.01f }, max(-1.1f, min(1.1f, hy)), hp, skin);

        gRamaBowHandW = ramaToWorld(bowHand);
        V3 dW = rotYv(dL, yaw);
        gRamaAimW = dW;
    }
    else
    {
        // victory: bow lowered in left hand, right hand raised in blessing
        V3 d = norm({ 0.35f, 0, 1.0f });
        handL = { 0.30f, 0.98f, 0.14f };
        elbL = ik2(shL, handL, 0.30f, 0.27f, { 0.5f, -0.2f, -0.6f }, e);
        handR = { -0.30f, 1.70f, 0.32f };
        elbR = ik2(shR, handR, 0.30f, 0.27f, { -0.6f, -0.5f, -0.2f }, e);
        drawLimb(shL, elbL, 0.052f, 0.042f, skin);
        drawLimb(elbL, handL, 0.042f, 0.032f, skin);
        drawHand(handL, skin);
        drawLimb(shR, elbR, 0.050f, 0.040f, skin);
        drawLimb(elbR, handR, 0.040f, 0.030f, skin);
        drawHand(handR, skin, 1.35f);
        drawRing(lerp3(shL, elbL, 0.5f), elbL - shL, 0.058f, goldMat);
        drawRing(lerp3(shR, elbR, 0.5f), elbR - shR, 0.056f, goldMat);
        drawBow(handL, d, { 0, 1, 0 }, false, handL, mk(0.45f, 0.24f, 0.08f, 6, 0.3f), goldMat);
        drawHeadRama({ 0, 1.70f + br, 0.01f }, 0.0f, 0.0f, skin);
        gHeadHalo = ramaToWorld({ 0, 1.75f, -0.1f });
    }
}

void drawHeadRavana(V3 pos, float yaw, float s, int idx, const Mat& skin)
{
    M4 saved = gBase;
    gBase = mul(saved, mul(translateM(pos), mul(rotY(yaw), scaleM({ s, s, s }))));
    Mat dark = mk(0.04f, 0.015f, 0.015f, 0, 0.1f), white = mk(0.95f, 0.93f, 0.85f, 0, 0.5f);
    Mat eye = mk(1.0f, 0.08f, 0.04f, 7, 0, 3.5f);
    M4 bL = rotZ(0.45f), bR = rotZ(-0.45f);
    drawP(gSphere, { 0, 0, 0 }, { 0.115f, 0.135f, 0.12f }, skin);
    drawP(gSphere, { 0, -0.085f, 0.02f }, { 0.085f, 0.08f, 0.1f }, skin);
    drawP(gSphere, { 0, -0.012f, 0.12f }, { 0.02f, 0.035f, 0.03f }, skin);
    drawP(gSphere, { 0, -0.08f, 0.10f }, { 0.05f, 0.012f, 0.03f }, dark);
    for (int sgn = -1; sgn <= 1; sgn += 2)
    {
        float x = sgn * 0.05f;
        drawP(gSphere, { x, 0.03f, 0.105f }, { 0.021f, 0.012f, 0.01f }, eye);
        drawP(gBox, { x, 0.066f, 0.108f }, { 0.065f, 0.016f, 0.02f }, dark, sgn < 0 ? &bL : &bR);
        drawLimb({ sgn * 0.022f, -0.075f, 0.115f }, { sgn * 0.022f, -0.115f, 0.115f }, 0.009f, 0.0f, white);
        drawLimb({ 0, -0.06f, 0.125f }, { sgn * 0.09f, -0.075f, 0.10f }, 0.012f, 0.006f, dark);
        drawLimb({ sgn * 0.09f, -0.075f, 0.10f }, { sgn * 0.125f, -0.035f, 0.08f }, 0.006f, 0.003f, dark);
        drawP(gSphere, { sgn * 0.115f, 0.0f, 0 }, { 0.014f, 0.04f, 0.026f }, skin);
        drawRing({ sgn * 0.12f, -0.05f, 0 }, { 1, 0, 0 }, 0.02f, goldMat);
    }
    drawLimb({ 0, 0.07f, 0 }, { 0, 0.125f, 0 }, 0.125f, 0.11f, goldMat);
    for (int k = 0; k < 5; k++)
    {
        float a = -1.0f + 2.0f * k / 4.0f;
        V3 b = { sinf(a) * 0.115f, 0.12f, cosf(a) * 0.115f };
        drawLimb(b, b + V3{ 0, 0.09f + 0.06f * (1.0f - fabsf(a)), 0 }, 0.022f, 0.0f, goldMat);
    }
    drawP(gSphere, { 0, 0.095f, 0.125f }, { 0.018f, 0.018f, 0.014f }, mk(0.9f, 0.05f, 0.1f, 3, 1.0f));
    (void)idx;
    gBase = saved;
}

void drawRavana(float time)
{
    float sink = gRavanaSink;
    gRavPos.y = terrainH(gRavPos.x, gRavPos.z) - sink * 3.2f;
        float shake = (gameState == EXPLODING) ? sinf(time * 60.0f) * 0.02f : 0.0f;
    float laugh = gLaughAmt;
    float lp = time * 16.0f;                                         // "ha ha ha" rhythm
    V3 jig = { 0, fabsf(sinf(lp * 0.5f)) * 0.07f * laugh, 0 };       // belly-laugh bounce
    float lean = -0.14f * laugh * (0.5f + 0.5f * sinf(lp * 0.5f));   // head thrown back
    float sway = 0.04f * laugh * sinf(lp * 0.25f);                   // side rocking
    gBase = mul(translateM(gRavPos + jig), mul(rotY(RAV_YAW), mul(rotZ(shake + sway), mul(rotX(lean), scaleM({ RAV_SCALE, RAV_SCALE, RAV_SCALE })))));

    Mat skin = mk(0.34f, 0.15f, 0.11f, 1, 0.35f);
    Mat cloth = mk(0.50f, 0.05f, 0.06f, 2, 0.1f);
    Mat iron = mk(0.13f, 0.13f, 0.15f, 3, 0.9f);
    float br = sinf(time * 1.4f) * 0.01f;

    // legs
    V3 hipL = { 0.16f, 0.93f, 0 }, hipR = { -0.16f, 0.93f, 0 };
    drawLeg(hipL, { 0.30f, 0.08f, 0.04f }, 0.14f, 0.085f, skin, cloth);
    drawLeg(hipR, { -0.30f, 0.08f, 0.04f }, 0.14f, 0.085f, skin, cloth);
    drawLimb({ 0.30f, 0.20f, 0.04f }, { 0.30f, 0.40f, 0.04f }, 0.075f, 0.08f, goldMat);
    drawLimb({ -0.30f, 0.20f, 0.04f }, { -0.30f, 0.40f, 0.04f }, 0.075f, 0.08f, goldMat);
    // skirt plates
    for (int i = 0; i < 10; i++)
    {
        float a = 2 * PI * i / 10;
        M4 r = mul(rotY(a), rotX(-0.18f));
        drawP(gBox, { sinf(a) * 0.30f, 0.80f, cosf(a) * 0.26f }, { 0.16f, 0.30f, 0.03f }, (i % 2) ? goldMat : iron, &r);
    }
    drawP(gBox, { 0, 1.03f, 0 }, { 0.52f, 0.07f, 0.34f }, goldMat);
    drawP(gSphere, { 0, 1.03f, 0.18f }, { 0.04f, 0.04f, 0.025f }, mk(0.9f, 0.05f, 0.1f, 3, 1.0f));

    // torso
    drawP(gSphere, { 0, 1.07f + br, 0 }, { 0.24f, 0.20f, 0.16f }, skin);
    drawP(gSphere, { 0, 1.36f + br, 0 }, { 0.32f, 0.30f, 0.19f }, skin);
    drawP(gSphere, { 0, 1.40f + br, 0.07f }, { 0.33f, 0.20f, 0.13f }, goldMat);
    drawP(gBox, { 0, 1.30f + br, 0.19f }, { 0.06f, 0.30f, 0.03f }, iron);
    drawP(gSphere, { 0, 1.38f + br, 0.20f }, { 0.03f, 0.04f, 0.02f }, mk(0.9f, 0.05f, 0.1f, 3, 1.0f));
    drawLimb({ 0, 1.5f, 0 }, { 0, 1.72f, 0.02f }, 0.10f, 0.085f, skin);
    // necklaces
    drawRing({ 0, 1.55f, 0.02f }, { 0, 1, 0.5f }, 0.20f, goldMat, true);
    drawRing({ 0, 1.48f, 0.04f }, { 0, 1, 0.6f }, 0.24f, mk(0.9f, 0.1f, 0.1f, 3, 1.0f), true);
    // pauldrons
    for (int s = -1; s <= 1; s += 2)
    {
        drawP(gSphere, { s * 0.40f, 1.56f + br, 0 }, { 0.17f, 0.12f, 0.16f }, goldMat);
        for (int k = 0; k < 3; k++)
        {
            float a = -0.5f + k * 0.5f;
            drawLimb({ s * 0.40f, 1.62f, a * 0.1f }, { s * (0.46f + 0.05f * k), 1.82f + 0.06f * k, a * 0.15f }, 0.04f, 0.0f, goldMat);
        }
    }
    // cape
    M4 hang = rotZ(-PI / 2);
    drawP(gCloth, { 0.0f, 1.62f, -0.24f }, { 1.45f, 0.95f, 1 }, cloth, &hang, 0.08f);

    // arms (4 of Ravana's many)
    struct Arm { V3 sh, hand, pole; };
    Arm arms[4] = {
        { { 0.36f, 1.50f, 0 },  { 0.62f, 1.00f, 0.28f },  { 0.3f, -0.5f, -0.5f } },   // mace (away side)
        { { 0.34f, 1.62f, -0.05f }, { 0.78f, 1.50f, 0.00f }, { 0.2f, 0.5f, -0.6f } }, // trident
        { { -0.36f, 1.50f, 0 }, { -0.64f, 1.02f, 0.34f }, { -0.3f, -0.5f, -0.5f } },  // shield
        { { -0.34f, 1.62f, -0.05f }, { -0.60f, 1.78f, 0.34f }, { -0.3f, 0.6f, -0.6f } } // sword
    };
    for (int i = 0; i < 4; i++)   // arms and weapons jerk up and down while laughing
    arms[i].hand = arms[i].hand + V3{ 0, laugh * (0.10f + 0.08f * sinf(lp + i * 1.3f)), laugh * 0.04f * sinf(lp * 0.5f + i) };
    for (int i = 0; i < 4; i++)
    {
        V3 e, el = ik2(arms[i].sh, arms[i].hand, 0.34f, 0.31f, arms[i].pole, e);
        drawLimb(arms[i].sh, el, 0.075f, 0.058f, skin);
        drawLimb(el, e, 0.058f, 0.045f, skin);
        drawP(gSphere, el, { 0.06f, 0.06f, 0.06f }, skin);
        drawHand(e, skin, 1.4f);
        drawRing(lerp3(arms[i].sh, el, 0.55f), el - arms[i].sh, 0.08f, goldMat);
        drawLimb(lerp3(el, e, 0.55f), e, 0.065f, 0.06f, goldMat);
    }
    // mace
    {
        V3 h = arms[0].hand, d = norm({ 0.15f, 1, 0.25f });
        drawLimb(h - d * 0.35f, h + d * 0.75f, 0.03f, 0.028f, woodMat);
        V3 top = h + d * 0.85f;
        drawP(gSphere, top, { 0.12f, 0.12f, 0.12f }, iron);
        for (int k = 0; k < 8; k++)
        {
            V3 o = norm({ cosf(k * 0.785f), sinf(k * 1.3f) * 0.8f, sinf(k * 0.785f) });
            drawLimb(top + o * 0.1f, top + o * 0.2f, 0.03f, 0.0f, steelMat);
        }
    }
    // trident
    {
        V3 h = arms[1].hand;
        drawLimb(h - V3{ 0, 0.8f, 0 }, h + V3{ 0, 1.1f, 0 }, 0.025f, 0.022f, goldMat);
        V3 t = h + V3{ 0, 1.1f, 0 };
        drawLimb(t, t + V3{ 0, 0.3f, 0 }, 0.03f, 0.0f, steelMat);
        drawLimb(t, t + V3{ 0.12f, 0.25f, 0 }, 0.02f, 0.0f, steelMat);
        drawLimb(t, t + V3{ -0.12f, 0.25f, 0 }, 0.02f, 0.0f, steelMat);
    }
    // shield
    {
        V3 c = arms[2].hand + V3{ -0.08f, 0.0f, 0.12f };
        V3 nrm = norm({ -0.7f, 0.0f, 0.8f });
        drawLimb(c - nrm * 0.03f, c + nrm * 0.03f, 0.34f, 0.34f, goldMat);
        drawLimb(c + nrm * 0.03f, c + nrm * 0.1f, 0.12f, 0.0f, steelMat);
        drawRing(c + nrm * 0.035f, nrm, 0.30f, iron, true);
    }
    // sword
    {
        V3 h = arms[3].hand, d = norm({ -0.2f, 1.0f, 0.3f });
        drawLimb(h - d * 0.12f, h + d * 0.1f, 0.03f, 0.03f, mk(0.2f, 0.08f, 0.05f, 6, 0.1f));
        drawLimb(h + d * 0.1f - V3{ 0.08f, 0, 0 }, h + d * 0.1f + V3{ 0.08f, 0, 0 }, 0.02f, 0.02f, goldMat);
        drawLimb(h + d * 0.1f, h + d * 1.15f, 0.045f, 0.01f, steelMat, 0.008f);
    }

    // ten heads
    for (int i = 0; i < 10; i++)
    {
        if (!headVisible(i))
        {
            if (headDefeated[i] || (i == currentEmotion && gameState == EXPLODING))
            {
                V3 hl = ravHeadLocal(i);
                drawLimb(hl - V3{ 0, 0.30f, 0 }, hl - V3{ 0, 0.05f, 0 }, 0.07f, 0.06f, mk(0.10f, 0.04f, 0.03f, 0, 0.1f));
            }
            continue;
        }
                V3 hl = ravHeadLocal(i);
        hl.y += laugh * 0.035f * sinf(lp + i * 0.7f);                     // every head bobs
        int col = i % 5;
        float hyaw = (col - 2) * -0.14f + laugh * 0.20f * sinf(lp * 0.5f + i);
        float hs = ((i / 5 == 0) ? 0.9f : 1.0f) * (1.0f + laugh * 0.05f * sinf(lp + i));
        drawLimb(hl - V3{ 0, 0.30f, 0 }, hl - V3{ 0, 0.05f, 0 }, 0.07f, 0.06f, skin);
        drawHeadRavana(hl, hyaw, hs, i, skin);
    }
    if (headVisible(currentEmotion)) gHeadHalo = ravToWorld(ravHeadLocal(currentEmotion));
    else gHeadHalo = { 0, -100, 0 };
}

void drawSoldier(const Sol& s, float time, int idx)
{
    gBase = mul(translateM(s.pos), rotY(s.yaw));
    Mat skin = s.team == 0 ? mk(0.33f, 0.22f, 0.17f, 1, 0.2f) : mk(0.28f, 0.12f, 0.10f, 1, 0.2f);
    Mat cloth = s.team == 0 ? mk(0.92f, 0.55f, 0.12f, 2, 0.1f) : mk(0.35f, 0.04f, 0.04f, 2, 0.1f);
    float bob = sinf(time * 1.3f + idx) * 0.01f;
    drawP(gSphere, { 0, 1.62f + bob, 0 }, { 0.09f, 0.11f, 0.10f }, skin);
    drawP(gSphere, { 0, 1.68f + bob, -0.01f }, { 0.10f, 0.07f, 0.11f }, steelMat);
    drawP(gSphere, { 0, 1.32f + bob, 0 }, { 0.20f, 0.27f, 0.12f }, s.team == 0 ? cloth : steelMat);
    drawLimb({ -0.09f, 0.95f, 0 }, { -0.10f, 0.05f, 0 }, 0.08f, 0.06f, cloth);
    drawLimb({ 0.09f, 0.95f, 0 }, { 0.10f, 0.05f, 0 }, 0.08f, 0.06f, cloth);
    drawLimb({ -0.22f, 1.45f, 0 }, { -0.30f, 1.05f, 0.10f }, 0.05f, 0.04f, skin);
    drawLimb({ 0.22f, 1.45f, 0 }, { 0.30f, 1.10f, 0.10f }, 0.05f, 0.04f, skin);
    drawLimb({ 0.30f, 0.1f, 0.10f }, { 0.30f, 2.3f, 0.10f }, 0.018f, 0.016f, woodMat);
    drawLimb({ 0.30f, 2.3f, 0.10f }, { 0.30f, 2.55f, 0.10f }, 0.03f, 0.0f, steelMat);
    drawLimb({ -0.36f, 1.2f, 0.18f }, { -0.40f, 1.2f, 0.20f }, 0.26f, 0.26f, s.team == 0 ? goldMat : steelMat);
    if (s.team == 1)
    {
        drawLimb({ -0.07f, 1.72f + bob, 0 }, { -0.12f, 1.92f + bob, 0 }, 0.025f, 0.0f, steelMat);
        drawLimb({ 0.07f, 1.72f + bob, 0 }, { 0.12f, 1.92f + bob, 0 }, 0.025f, 0.0f, steelMat);
    }
}

// ----------------------------------------------------------------------------
//  World rendering
// ----------------------------------------------------------------------------
void renderProps(const vector<Prop>& v)
{
    for (const Prop& p : v) drawMesh(*p.m, p.model, p.mat, p.taper, p.wave, p.cast);
}

void drawFlyingArrow();
int gSceneKind = 0;   // 0 intro, 1 battle, 2 victory
V3 gTargetW = { 3.8f, 3.0f, 0 };

void renderWorld(float time)
{
    if (gSceneKind == 0)
    {
        renderProps(introProps);
        // floating sky lanterns
        gBase = ident();
        for (int i = 0; i < 12; i++)
        {
            float y = 3.0f + fmodf(time * 0.5f * (0.6f + 0.1f * i) + i * 1.7f, 22.0f);
            float x = -18.0f + i * 3.2f + sinf(time * 0.4f + i) * 1.2f;
            float z = 4.0f - (i % 4) * 5.0f;
            drawP(gSphere, { x, y, z }, { 0.30f, 0.38f, 0.30f }, mk(1.0f, 0.55f, 0.15f, 7, 0, 2.2f));
        }
        return;
    }
    drawMesh(gTerrain, ident(), groundMat, -1, 0, false);
    renderProps(battleProps);
    if (gSceneKind == 2) renderProps(victoryProps);
    for (size_t i = 0; i < soldiers.size(); i++)
    {
        V3 d = soldiers[i].pos - camPos;
        if (dot(d, d) > 70.0f * 70.0f) continue;
        drawSoldier(soldiers[i], time, (int)i);
    }
    if (gSceneKind == 1)
    {
        drawFlyingArrow();
        drawRama(time, false, gTargetW);
        if (gRavanaSink < 0.99f) drawRavana(time);
    }
    else
    {
        drawRama(time, true, gTargetW);
    }
}

// ----------------------------------------------------------------------------
//  UI (2D overlay) with stroke-vector font
// ----------------------------------------------------------------------------
struct UVertex { float x, y, r, g, b, a; };
vector<UVertex> uiV;
float ar = 2.0f / 3.0f;

struct P2 { float x, y; Col c; float a; };
P2 p2(float x, float y, Col c, float a = 1.0f) { return { x, y, c, a }; }
void uTri(P2 a, P2 b, P2 c)
{
    uiV.push_back({ a.x, a.y, a.c.r, a.c.g, a.c.b, a.a });
    uiV.push_back({ b.x, b.y, b.c.r, b.c.g, b.c.b, b.a });
    uiV.push_back({ c.x, c.y, c.c.r, c.c.g, c.c.b, c.a });
}
void uQuad(P2 a, P2 b, P2 c, P2 d) { uTri(a, b, c); uTri(a, c, d); }
void uVGrad(float x1, float y1, float x2, float y2, Col bot, Col top, float aB = 1, float aT = 1)
{
    uQuad(p2(x1, y1, bot, aB), p2(x2, y1, bot, aB), p2(x2, y2, top, aT), p2(x1, y2, top, aT));
}
void uCircle(float cx, float cy, float r, Col c, float a, int n = 6)
{
    for (int i = 0; i < n; i++)
    {
        float a1 = 2 * PI * i / n, a2 = 2 * PI * (i + 1) / n;
        uTri(p2(cx, cy, c, a), p2(cx + cosf(a1) * r * ar, cy + sinf(a1) * r, c, a), p2(cx + cosf(a2) * r * ar, cy + sinf(a2) * r, c, a));
    }
}
void uRadial(float cx, float cy, float rw, float rh, Col c, float a, int rings = 3, int n = 24)
{
    for (int k = 0; k < rings; k++)
    {
        float t0 = (float)k / rings, t1 = (float)(k + 1) / rings;
        float a0 = a * (1 - t0) * (1 - t0), a1 = a * (1 - t1) * (1 - t1);
        for (int i = 0; i < n; i++)
        {
            float an1 = 2 * PI * i / n, an2 = 2 * PI * (i + 1) / n;
            P2 p1 = p2(cx + cosf(an1) * rw * ar * t1, cy + sinf(an1) * rh * t1, c, a1);
            P2 q2 = p2(cx + cosf(an2) * rw * ar * t1, cy + sinf(an2) * rh * t1, c, a1);
            if (k == 0) uTri(p2(cx, cy, c, a0), p1, q2);
            else
            {
                P2 i1 = p2(cx + cosf(an1) * rw * ar * t0, cy + sinf(an1) * rh * t0, c, a0);
                P2 i2 = p2(cx + cosf(an2) * rw * ar * t0, cy + sinf(an2) * rh * t0, c, a0);
                uQuad(i1, p1, q2, i2);
            }
        }
    }
}
void uLine(float x1, float y1, float x2, float y2, float w, Col c1, Col c2, float a)
{
    float dx = (x2 - x1) / ar, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-6f) return;
    float nx = -dy / l * w * 0.5f * ar, ny = dx / l * w * 0.5f;
    uQuad(p2(x1 + nx, y1 + ny, c1, a), p2(x1 - nx, y1 - ny, c1, a), p2(x2 - nx, y2 - ny, c2, a), p2(x2 + nx, y2 + ny, c2, a));
}
void uRound(float x1, float y1, float x2, float y2, float rr, Col top, Col bot, float a)
{
    float rx = rr * ar;
    auto colAt = [&](float y) { return mixc(bot, top, (y - y1) / (y2 - y1)); };
    uVGrad(x1 + rx, y1, x2 - rx, y2, bot, top, a, a);
    uVGrad(x1, y1 + rr, x1 + rx, y2 - rr, colAt(y1 + rr), colAt(y2 - rr), a, a);
    uVGrad(x2 - rx, y1 + rr, x2, y2 - rr, colAt(y1 + rr), colAt(y2 - rr), a, a);
    float cxs[4] = { x1 + rx, x2 - rx, x2 - rx, x1 + rx }, cys[4] = { y1 + rr, y1 + rr, y2 - rr, y2 - rr };
    float a0s[4] = { PI, 1.5f * PI, 0.0f, 0.5f * PI };
    for (int k = 0; k < 4; k++)
    {
        Col cc = colAt(cys[k]);
        for (int i = 0; i < 6; i++)
        {
            float a1 = a0s[k] + 0.5f * PI * i / 6.0f, a2 = a0s[k] + 0.5f * PI * (i + 1) / 6.0f;
            uTri(p2(cxs[k], cys[k], cc, a), p2(cxs[k] + cosf(a1) * rx, cys[k] + sinf(a1) * rr, cc, a), p2(cxs[k] + cosf(a2) * rx, cys[k] + sinf(a2) * rr, cc, a));
        }
    }
}
void uFramed(float x1, float y1, float x2, float y2, float rr, Col top, Col bot, float a)
{
    float bt = 0.009f;
    uRound(x1 - bt * ar, y1 - bt, x2 + bt * ar, y2 + bt, rr + bt * 0.6f, { 1.0f, 0.82f, 0.40f }, { 0.65f, 0.38f, 0.10f }, min(1.0f, a + 0.15f));
    uRound(x1, y1, x2, y2, rr, top, bot, a);
    float in = 0.014f;
    uRound(x1 + in * ar, y1 + in, x2 - in * ar, y2 - in, rr * 0.8f, { 1, 0.85f, 0.45f }, { 1, 0.7f, 0.25f }, 0.05f);
}

// --- stroke font. Glyph grid: x 0..4, y 0..6, polylines separated by '|'
const char* glyphStrokes(char c)
{
    switch (c)
    {
        case 'A': return "0,0 0,4 2,6 4,4 4,0|0,3 4,3";
        case 'B': return "0,0 0,6 3,6 4,5 4,4 3,3 0,3|3,3 4,2 4,1 3,0 0,0";
        case 'C': return "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1";
        case 'D': return "0,0 0,6 2,6 4,4 4,2 2,0 0,0";
        case 'E': return "4,6 0,6 0,0 4,0|0,3 3,3";
        case 'F': return "4,6 0,6 0,0|0,3 3,3";
        case 'G': return "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1 4,3 2,3";
        case 'H': return "0,0 0,6|4,0 4,6|0,3 4,3";
        case 'I': return "1,6 3,6|2,6 2,0|1,0 3,0";
        case 'J': return "4,6 4,1 3,0 1,0 0,1";
        case 'K': return "0,0 0,6|4,6 0,2|1.5,3.2 4,0";
        case 'L': return "0,6 0,0 4,0";
        case 'M': return "0,0 0,6 2,3 4,6 4,0";
        case 'N': return "0,0 0,6 4,0 4,6";
        case 'O': return "1,0 0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0";
        case 'P': return "0,0 0,6 3,6 4,5 4,4 3,3 0,3";
        case 'Q': return "1,0 0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0|2.5,2 4,0";
        case 'R': return "0,0 0,6 3,6 4,5 4,4 3,3 0,3|2,3 4,0";
        case 'S': return "4,5 3,6 1,6 0,5 0,4 1,3 3,3 4,2 4,1 3,0 1,0 0,1";
        case 'T': return "0,6 4,6|2,6 2,0";
        case 'U': return "0,6 0,1 1,0 3,0 4,1 4,6";
        case 'V': return "0,6 2,0 4,6";
        case 'W': return "0,6 1,0 2,3 3,0 4,6";
        case 'X': return "0,6 4,0|4,6 0,0";
        case 'Y': return "0,6 2,3 4,6|2,3 2,0";
        case 'Z': return "0,6 4,6 0,0 4,0";
        case '0': return "1,0 0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0|1,1.5 3,4.5";
        case '1': return "1,5 2,6 2,0|1,0 3,0";
        case '2': return "0,5 1,6 3,6 4,5 4,4 0,0 4,0";
        case '3': return "0,5 1,6 3,6 4,5 4,4 3,3 1.5,3|3,3 4,2 4,1 3,0 1,0 0,1";
        case '4': return "3,0 3,6 0,2 4,2";
        case '5': return "4,6 0,6 0,3 3,3 4,2 4,1 3,0 1,0 0,1";
        case '6': return "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1 4,2 3,3 0,3";
        case '7': return "0,6 4,6 1.5,0";
        case '8': return "1,3 0,4 0,5 1,6 3,6 4,5 4,4 3,3 1,3 0,2 0,1 1,0 3,0 4,1 4,2 3,3";
        case '9': return "0,1 1,0 3,0 4,1 4,5 3,6 1,6 0,5 0,4 1,3 4,3";
        case ':': return "2,1 2,1.2|2,4 2,4.2";
        case '.': return "2,0 2,0.2";
        case ',': return "2,0.4 1.5,-0.8";
        case '!': return "2,6 2,2|2,0 2,0.2";
        case '\'': return "2,6 2,4.5";
        case '"': return "1,6 1,4.5|3,6 3,4.5";
        case '-': return "0.5,3 3.5,3";
        case '/': return "0,0 4,6";
        case '?': return "0,5 1,6 3,6 4,5 4,4 2,3 2,2|2,0 2,0.2";
        default: return "";
    }
}

float textW(const string& s, float h)
{
    float u = h / 6.0f;
    return (float)s.length() * 5.8f * u * ar - 1.8f * u * ar;
}

void strokeText(const string& text, float x, float ytop, float h, float wMul, Col top, Col bot, float a, bool grad)
{
    float u = h / 6.0f;
    float w = 0.72f * u * wMul;
    for (char ch : text)
    {
        const char* s = glyphStrokes((char)toupper((unsigned char)ch));
        vector<pair<float, float>> pts;
        while (*s)
        {
            pts.clear();
            while (*s && *s != '|')
            {
                char* e;
                float gx = strtof(s, &e); s = e;
                if (*s == ',') s++;
                float gy = strtof(s, &e); s = e;
                while (*s == ' ') s++;
                pts.push_back({ gx, gy });
            }
            if (*s == '|') s++;
            for (size_t i = 0; i < pts.size(); i++)
            {
                float px = x + (pts[i].first + 0.12f * pts[i].second) * u * ar, py = ytop - (6.0f - pts[i].second) * u;
                Col c = grad ? mixc(bot, top, pts[i].second / 6.0f) : top;
                uCircle(px, py, w * 0.5f, c, a, 5);
                if (i > 0)
                {
                    float qx = x + (pts[i - 1].first + 0.12f * pts[i - 1].second) * u * ar, qy = ytop - (6.0f - pts[i - 1].second) * u;
                    Col c0 = grad ? mixc(bot, top, pts[i - 1].second / 6.0f) : top;
                    uLine(qx, qy, px, py, w, c0, c, a);
                }
            }
        }
        x += 5.8f * u * ar;
    }
}

void uiText(const string& t, float x, float ytop, float h, Col top, Col bot, float a = 1.0f, bool glowOn = false)
{
    float u = h / 6.0f;
    if (glowOn) uRadial(x + textW(t, h) * 0.5f, ytop - h * 0.5f, textW(t, h) * 0.5f / ar * 1.1f, h * 1.1f, bot, 0.20f * a, 3, 20);
    if (a > 0.03f) strokeText(t, x + 0.5f * u * ar, ytop - 0.5f * u, h, 1.5f, { 0, 0, 0 }, { 0, 0, 0 }, 0.45f * a, false);
    if (h > 0.035f) strokeText(t, x, ytop, h, 1.7f, { 0.16f, 0.05f, 0.02f }, { 0.16f, 0.05f, 0.02f }, 0.95f * a, false);
    strokeText(t, x, ytop, h, 1.0f, top, bot, a, true);
}
void uiTextAt(const string& t, float cx, float ytop, float h, Col top, Col bot, float a = 1.0f, bool glowOn = false)
{
    uiText(t, cx - textW(t, h) * 0.5f, ytop, h, top, bot, a, glowOn);
}
void uiTextC(const string& t, float ytop, float h, Col top, Col bot, float a = 1.0f, bool glowOn = false)
{
    uiTextAt(t, 0.0f, ytop, h, top, bot, a, glowOn);
}

const Col GOLD_T = { 1.0f, 0.93f, 0.62f }, GOLD_B = { 0.95f, 0.58f, 0.15f };
const Col CREAM_T = { 1.0f, 0.97f, 0.88f }, CREAM_B = { 0.92f, 0.82f, 0.64f };

struct Button { float x1, y1, x2, y2; };
Button yesButton = { -0.43f, -0.70f, -0.08f, -0.56f };
Button noButton = { 0.08f, -0.70f, 0.43f, -0.56f };
Button defeatButton = { 0.22f, -0.92f, 0.74f, -0.83f };
bool isHovered(Button b, float mx, float my) { return mx >= b.x1 && mx <= b.x2 && my >= b.y1 && my <= b.y2; }

void drawButton(Button b, const string& label, bool hovered)
{
    float h = b.y2 - b.y1, rr = h * 0.36f, cx = (b.x1 + b.x2) * 0.5f, cy = (b.y1 + b.y2) * 0.5f;
    Col top = hovered ? Col{ 1.0f, 0.80f, 0.36f } : Col{ 0.78f, 0.42f, 0.14f };
    Col bot = hovered ? Col{ 0.88f, 0.42f, 0.08f } : Col{ 0.40f, 0.17f, 0.06f };
    if (hovered) uRadial(cx, cy, (b.x2 - b.x1) / ar * 0.75f, h * 1.8f, { 1.0f, 0.6f, 0.15f }, 0.30f, 3, 28);
    uRound(b.x1 + 0.006f, b.y1 - 0.014f, b.x2 + 0.006f, b.y2 - 0.014f, rr, { 0, 0, 0 }, { 0, 0, 0 }, 0.45f);
    uRound(b.x1 - 0.008f * ar, b.y1 - 0.008f, b.x2 + 0.008f * ar, b.y2 + 0.008f, rr + 0.006f, { 1.0f, 0.86f, 0.45f }, { 0.75f, 0.45f, 0.12f }, 1.0f);
    uRound(b.x1, b.y1, b.x2, b.y2, rr, top, bot, 1.0f);
    uRound(b.x1 + 0.008f, cy, b.x2 - 0.008f, b.y2 - 0.006f, rr * 0.7f, { 1, 1, 1 }, { 1, 0.9f, 0.7f }, 0.14f);
    float th = (label.length() > 6) ? 0.036f : 0.055f;
    uiTextAt(label, cx, cy + th * 0.5f, th, { 1.0f, 0.98f, 0.85f }, { 1.0f, 0.82f, 0.45f }, 1.0f, hovered);
}

void drawVignette()
{
    int n = 40;
    for (int i = 0; i < n; i++)
    {
        float a1 = 2 * PI * i / n, a2 = 2 * PI * (i + 1) / n;
        float ri = 0.75f, ro = 1.9f;
        P2 i1 = p2(cosf(a1) * ri * 1.15f, sinf(a1) * ri, { 0, 0, 0 }, 0.0f), i2 = p2(cosf(a2) * ri * 1.15f, sinf(a2) * ri, { 0, 0, 0 }, 0.0f);
        P2 o1 = p2(cosf(a1) * ro * 1.15f, sinf(a1) * ro, { 0, 0, 0 }, 0.75f), o2 = p2(cosf(a2) * ro * 1.15f, sinf(a2) * ro, { 0, 0, 0 }, 0.75f);
        uQuad(i1, o1, o2, i2);
    }
}

void drawIntroUI(float mx, float my)
{
    float pulse = 0.9f + 0.1f * sinf(gTime * 2.0f);
    uRadial(0.0f, 0.86f, 0.9f, 0.18f, { 1.0f, 0.6f, 0.2f }, 0.18f * pulse, 3, 28);
    uiTextC("ANTAR VIJAY", 0.80f, 0.17f, GOLD_T, GOLD_B, 1.0f, true);
    uiTextC("THE VICTORY WITHIN", 0.61f, 0.05f, CREAM_T, { 1.0f, 0.78f, 0.45f }, 1.0f, false);

    float slide = min(introProgress, 1.0f);
    float panelY = -0.55f + (1.0f - slide) * 0.45f;
    float a = slide;
    uFramed(-0.82f, panelY - 0.18f, 0.82f, panelY + 0.95f, 0.045f, { 0.12f, 0.045f, 0.14f }, { 0.05f, 0.02f, 0.09f }, 0.80f * a);

    uiTextC("A JOURNEY TOWARDS THE LIGHT WITHIN", panelY + 0.88f, 0.050f, GOLD_T, GOLD_B, a, true);
    float dy = panelY + 0.73f;
    uVGrad(-0.50f, dy, -0.04f, dy + 0.004f, { 0.85f, 0.55f, 0.15f }, { 0.85f, 0.55f, 0.15f }, a, a);
    uVGrad(0.04f, dy, 0.50f, dy + 0.004f, { 0.85f, 0.55f, 0.15f }, { 0.85f, 0.55f, 0.15f }, a, a);
    uQuad(p2(0, dy + 0.022f, { 1, 0.8f, 0.3f }, a), p2(0.016f, dy + 0.002f, { 1, 0.6f, 0.2f }, a), p2(0, dy - 0.018f, { 0.8f, 0.4f, 0.1f }, a), p2(-0.016f, dy + 0.002f, { 1, 0.6f, 0.2f }, a));

    uiTextC("DIWALI CELEBRATES THE VICTORY OF GOOD OVER EVIL.", panelY + 0.64f, 0.040f, CREAM_T, CREAM_B, a);
    uiTextC("BUT THE GREATEST BATTLE IS OFTEN WITHIN OURSELVES.", panelY + 0.50f, 0.040f, CREAM_T, CREAM_B, a);
    uiTextC("RAVANA'S TEN HEADS REMIND US OF QUALITIES", panelY + 0.36f, 0.040f, CREAM_T, CREAM_B, a);
    uiTextC("WE MUST OVERCOME WITHIN OURSELVES.", panelY + 0.22f, 0.040f, CREAM_T, CREAM_B, a);
    uiTextC("ARE YOU READY TO BEGIN YOUR JOURNEY?", panelY + 0.08f, 0.046f, GOLD_T, GOLD_B, a, true);

    if (introProgress > 0.7f)
    {
        drawButton(yesButton, "YES", isHovered(yesButton, mx, my));
        drawButton(noButton, "NO", isHovered(noButton, mx, my));
    }
}

void drawJourneyUI(float mx, float my)
{
    uiText("EMOTIONS CONQUERED", -0.95f, 0.95f, 0.030f, CREAM_T, CREAM_B, 0.95f);
    for (int i = 0; i < 10; i++)
    {
        float x = -0.93f + i * 0.052f, y = 0.86f;
        bool lit = headDefeated[i];
        uRadial(x, y + 0.01f, lit ? 0.05f : 0.0f, lit ? 0.05f : 0.0f, { 1.0f, 0.6f, 0.2f }, lit ? 0.55f : 0.0f, 3, 14);
        uCircle(x, y, 0.012f, lit ? Col{ 1.0f, 0.8f, 0.3f } : Col{ 0.25f, 0.12f, 0.06f }, 1.0f, 10);
        if (i == currentEmotion && gameState != VICTORY)
            uCircle(x, y, 0.017f, { 1.0f, 0.9f, 0.4f }, 0.35f + 0.25f * sinf(gTime * 4.0f), 12);
    }

    // controls hint
    uiText("RIGHT-DRAG: LOOK   WHEEL: ZOOM   WASD: WALK   Q/E: HEIGHT   R: RESET VIEW", -0.97f, -0.945f, 0.026f, { 0.9f, 0.85f, 0.75f }, { 0.7f, 0.6f, 0.5f }, 0.85f);

    if (gameState == VICTORY) return;

    // speech bubble anchored to the head in 3D
    float nx, ny;
    if (gHeadHalo.y > -50 && projectNDC(gHeadHalo + V3{ 0, 0.55f, 0 }, nx, ny) && fabsf(nx) < 1.0f && ny < 0.75f && ny > -0.5f)
    {
        string desc = emotions[currentEmotion].description, l1 = desc, l2;
        if (desc.length() > 24)
        {
            size_t sp = desc.rfind(' ', 24);
            if (sp != string::npos) { l1 = desc.substr(0, sp); l2 = desc.substr(sp + 1); }
        }
        float w = 0.74f, bx1 = max(-0.97f, min(nx - w * 0.5f, 0.97f - w)), by1 = ny + 0.06f, by2 = by1 + 0.24f;
        uFramed(bx1, by1, bx1 + w, by2, 0.03f, { 0.14f, 0.06f, 0.14f }, { 0.06f, 0.02f, 0.09f }, 0.92f);
        float px = max(bx1 + 0.05f, min(nx, bx1 + w - 0.05f));
        uTri(p2(px - 0.022f, by1 + 0.002f, { 1.0f, 0.8f, 0.35f }), p2(px + 0.022f, by1 + 0.002f, { 1.0f, 0.8f, 0.35f }), p2(nx, by1 - 0.04f, { 1.0f, 0.8f, 0.35f }));
        uiTextAt(l1, bx1 + w * 0.5f, by2 - 0.055f, 0.045f, CREAM_T, CREAM_B);
        if (!l2.empty()) uiTextAt(l2, bx1 + w * 0.5f, by2 - 0.125f, 0.045f, CREAM_T, CREAM_B);
    }

    // dialogue panel
    float x1 = 0.10f, y1 = -0.96f, x2 = 0.86f, y2 = -0.58f, cx = (x1 + x2) * 0.5f;
    uFramed(x1, y1, x2, y2, 0.035f, { 0.12f, 0.04f, 0.13f }, { 0.05f, 0.015f, 0.08f }, 0.93f);
    uiTextAt("EMOTION " + to_string(min(currentEmotion + 1, 10)) + " OF 10", cx, -0.615f, 0.028f, { 0.95f, 0.78f, 0.5f }, { 0.8f, 0.55f, 0.3f }, 0.95f);
    uiTextAt(emotions[currentEmotion].name, cx, -0.655f, 0.065f, GOLD_T, GOLD_B, 1.0f, true);
    {
        string desc = emotions[currentEmotion].description, l1 = desc, l2;
        if (desc.length() > 36)
        {
            size_t sp = desc.rfind(' ', 36);
            if (sp != string::npos) { l1 = desc.substr(0, sp); l2 = desc.substr(sp + 1); }
        }
        uiTextAt(l1, cx, -0.735f, 0.030f, CREAM_T, CREAM_B, 0.95f);
        if (!l2.empty()) uiTextAt(l2, cx, -0.775f, 0.030f, CREAM_T, CREAM_B, 0.95f);
    }
    if (gameState == WAITING) drawButton(defeatButton, "DEFEAT THIS EMOTION", isHovered(defeatButton, mx, my));
}

void drawVictoryUI()
{
    uFramed(-0.88f, -0.99f, 0.88f, -0.51f, 0.04f, { 0.12f, 0.04f, 0.07f }, { 0.05f, 0.015f, 0.04f }, 0.88f);
    uiTextC("ANTAR VIJAY", -0.54f, 0.085f, GOLD_T, GOLD_B, 1.0f, true);
    uiTextC("THE VICTORY WITHIN", -0.64f, 0.036f, CREAM_T, { 1.0f, 0.78f, 0.45f });
    uiTextC("\"EVERY VICTORY BEGINS WITH CONQUERING", -0.705f, 0.030f, { 1, 1, 1 }, { 0.9f, 0.9f, 0.9f });
    uiTextC("THE DARKNESS WITHIN OURSELVES.\"", -0.75f, 0.030f, { 1, 1, 1 }, { 0.9f, 0.9f, 0.9f });
    uiTextC("HAPPY DIWALI!", -0.805f, 0.055f, GOLD_T, GOLD_B, 1.0f, true);
    uiTextC("MAY THE LIGHT WITHIN YOU ALWAYS OVERCOME THE DARK", -0.89f, 0.028f, CREAM_T, CREAM_B);
    uiText("RIGHT-DRAG: LOOK   WHEEL: ZOOM   WASD: WALK   R: RESET VIEW", -0.97f, -0.45f, 0.024f, { 0.9f, 0.85f, 0.75f }, { 0.7f, 0.6f, 0.5f }, 0.8f);
}

// ----------------------------------------------------------------------------
//  Arrow flight + explosion (3D)
// ----------------------------------------------------------------------------
void spawnExplosion(V3 p)
{
    for (int i = 0; i < 90; i++) emit(0, p, randDir() * frange(3.0f, 11.0f), frange(0.6f, 1.5f), 0.07f, { 1.0f, frange(0.5f, 0.9f), 0.2f });
    for (int i = 0; i < 18; i++) emit(3, p + randDir() * 0.2f, randDir() * frange(0.5f, 2.5f), frange(0.5f, 1.1f), frange(0.5f, 1.1f), { 1.0f, 0.5f, 0.12f });
    for (int i = 0; i < 16; i++) emit(2, p, randDir() * frange(0.5f, 2.0f) + V3{ 0, 1.5f, 0 }, frange(2.0f, 4.0f), frange(0.5f, 0.9f), { 0.12f, 0.09f, 0.09f }, 3.0f);
    for (int i = 0; i < 30; i++) emit(1, p, randDir() * frange(1.0f, 4.0f), frange(1.0f, 2.2f), 0.06f, { 1.0f, 0.6f, 0.2f });
    emit(3, p, { 0, 0, 0 }, 0.3f, 2.4f, { 1.0f, 0.95f, 0.75f });
    dynLightPos = p;
    dynLightK = 18.0f;
}
float gArrowFlightTime = 1.2f;  
bool gArrowVisible = false;
V3 gArrowTip = { 0, 0, 0 }, gArrowDir = { 1, 0, 0 };

void drawFlyingArrow()
{
    if (!gArrowVisible) return;
    gBase = ident();
    drawArrowShape(gArrowTip - gArrowDir * 0.95f, gArrowDir, 0.95f);
}

void updateGameplay(float dt, float time)
{
    gArrowVisible = false;
    // keep a live target for aiming
    int tIdx = currentEmotion;
    if (tIdx > 9) tIdx = 9;
    if (gameState != VICTORY) gTargetW = ravToWorld(ravHeadLocal(tIdx));

    static V3 tipStart;
    if (gameState == SHOOTING)
    {
        if (arrowAnimProgress == 0.0f)
        {
            tipStart = gRamaBowHandW + gRamaAimW * 0.29f;
        }
        arrowAnimProgress += dt / gArrowFlightTime;
        if (arrowAnimProgress >= 1.0f)
        {
            arrowAnimProgress = 1.0f;
            gameState = EXPLODING;
            explosionAnimProgress = 0.0f;
            spawnExplosion(gTargetW);
        }
        V3 tip = lerp3(tipStart, gTargetW, arrowAnimProgress);
        V3 dir = norm(gTargetW - tipStart);
        gArrowVisible = true; gArrowTip = tip; gArrowDir = dir;
        for (int k = 0; k < 3; k++)
            emit(3, tip - dir * frange(0.0f, 0.5f), randDir() * 0.4f, 0.35f, frange(0.15f, 0.3f), { 1.0f, 0.55f, 0.15f });
        emit(1, tip, randDir() * 0.8f, 0.8f, 0.05f, { 1.0f, 0.75f, 0.3f });
        dynLightPos = tip; dynLightK = 4.0f;
    }
    else if (gameState == EXPLODING)
    {
        explosionAnimProgress += dt * 1.7f;
        dynLightK = 18.0f * expf(-5.0f * explosionAnimProgress);
        if (explosionAnimProgress >= 1.0f)
        {
            headDefeated[currentEmotion] = true;
            defeatTime[currentEmotion] = time;
            if (currentEmotion < 9) { currentEmotion++; gameState = WAITING; }
            else { gameState = VICTORY; challengesCompleted = true; }
        }
    }
    else dynLightK = max(0.0f, dynLightK - dt * 10.0f);

    // smoke from decapitated necks
    for (int i = 0; i < 10; i++)
        if (headDefeated[i] && time - defeatTime[i] < 4.0f && frand() < dt * 14.0f)
        {
            V3 p = ravToWorld(ravHeadLocal(i) - V3{ 0, 0.08f, 0 });
            emit(2, p, { frange(-0.2f, 0.2f), frange(0.7f, 1.3f), frange(-0.2f, 0.2f) }, frange(1.5f, 2.6f), 0.28f, { 0.12f, 0.09f, 0.09f }, 3.0f);
            if (frand() < 0.5f) emit(3, p, { 0, 0.8f, 0 }, 0.5f, 0.25f, { 1.0f, 0.45f, 0.1f });
        }
}
// ----------------------------------------------------------------------------
//  Audio
//  Native build keeps Windows MCI. Browser build uses HTMLAudioElement.
// ----------------------------------------------------------------------------
static bool gAudioOk[3] = { false, false, false };

#ifdef __EMSCRIPTEN__
void initAudio()
{
    // Browser audio starts only after a user gesture; play functions are called
    // from the game's interaction flow after the landing screen.
    gAudioOk[0] = gAudioOk[1] = gAudioOk[2] = true;
    gArrowFlightTime = 1.0f;
    gLaughDur = 4.0f;
}
void playLaughSound()
{
    EM_ASM({ const a = document.getElementById('laughfx'); if (a) { a.currentTime = 0; a.play().catch(()=>{}); } });
    gLaughTimer = gLaughDur;
}
void stopLaughSound()
{
    EM_ASM({ const a = document.getElementById('laughfx'); if (a) a.pause(); });
    gLaughTimer = 0.0f;
}
void playArrowSound()
{
    EM_ASM({ const a = document.getElementById('arrowfx'); if (a) { a.currentTime = 0; a.play().catch(()=>{}); } });
}
void playTitleSong()
{
    EM_ASM({ const a = document.getElementById('titlesong'); if (a) { a.currentTime = 0; a.play().catch(()=>{}); } });
}
void shutdownAudio()
{
    EM_ASM({
    document.getElementById("arrowfx").pause();
    document.getElementById("titlesong").pause();
    document.getElementById("laughfx").pause();
    });
}
#else
static bool mciOpen(const string& alias, const string& file)
{
    char buf[MAX_PATH];
    GetModuleFileNameA(NULL, buf, MAX_PATH);
    string exe = buf;
    size_t s = exe.find_last_of("\\/");
    string dir = (s == string::npos) ? string(".") : exe.substr(0, s);
    string tries[2] = { dir + "\\assets\\audio\\" + file, "assets\\audio\\" + file };
    for (int i = 0; i < 2; i++)
    {
        string cmd = "open \"" + tries[i] + "\" type waveaudio alias " + alias;
        if (mciSendStringA(cmd.c_str(), NULL, 0, NULL) == 0) return true;
    }
    cout << "Could not load sound: " << file << endl;
    return false;
}
void initAudio()
{
    gAudioOk[0] = mciOpen("arrowfx", "teer-dhanush-green-screen-videos-effects_UOhEfrtz.wav");
    gAudioOk[1] = mciOpen("titlesong", "ramayan-title-song-credit-ramanand-sagar_2mNz2RcO.wav");
    gAudioOk[2] = mciOpen("laughfx", "ravan_laugh.wav");
    char ret[64] = { 0 };
    if (gAudioOk[0]) { mciSendStringA("set arrowfx time format milliseconds", NULL, 0, NULL); if (mciSendStringA("status arrowfx length", ret, 64, NULL) == 0) gArrowFlightTime = max(0.6f, min(3.0f, atoi(ret) / 1000.0f)); }
    if (gAudioOk[2]) { mciSendStringA("set laughfx time format milliseconds", NULL, 0, NULL); if (mciSendStringA("status laughfx length", ret, 64, NULL) == 0) gLaughDur = max(1.0f, atoi(ret) / 1000.0f); else gLaughDur = 4.0f; }
}
void playLaughSound() { if (!gAudioOk[2]) return; mciSendStringA("seek laughfx to start", NULL, 0, NULL); mciSendStringA("play laughfx from 0", NULL, 0, NULL); gLaughTimer = gLaughDur; }
void stopLaughSound() { if (gAudioOk[2]) mciSendStringA("stop laughfx", NULL, 0, NULL); gLaughTimer = 0.0f; }
void playArrowSound() { if (!gAudioOk[0]) return; mciSendStringA("seek arrowfx to start", NULL, 0, NULL); mciSendStringA("play arrowfx from 0", NULL, 0, NULL); }
void playTitleSong() { if (!gAudioOk[1]) return; mciSendStringA("seek titlesong to start", NULL, 0, NULL); mciSendStringA("play titlesong from 0", NULL, 0, NULL); }
void shutdownAudio() { mciSendStringA("close all", NULL, 0, NULL); }
#endif

// ----------------------------------------------------------------------------
//  Main
// ----------------------------------------------------------------------------
void scrollCallback(GLFWwindow*, double, double yoff) { gScroll += (float)yoff; }

GLuint shadowFBO = 0, shadowTex = 0;
const int SHADOW_SIZE = 2048;

// State shared by the desktop loop and the Emscripten frame callback.
static GLFWwindow* gWindow = nullptr;
static GLuint gUiVAO = 0, gUiVBO = 0, gSkyVAO = 0;
static double gLastMX = 0.0, gLastMY = 0.0;
static bool gRmbPrev = false;
static float gPrevTime = 0.0f;

void setMainUniformsPerFrame()
{
    glUniformMatrix4fv(L.vp, 1, GL_FALSE, gVP.m);
    glUniformMatrix4fv(L.lvp, 1, GL_FALSE, gLVP.m);
    glUniform3f(L.cam, camPos.x, camPos.y, camPos.z);
    glUniform1f(L.time, gTime);
    glUniform1i(L.nl, gNL);
    if (gNL > 0)
    {
        glUniform3fv(L.lp, gNL, gLP);
        glUniform3fv(L.lc, gNL, gLC);
    }
    glUniform1i(L.shadow, 0);
    applyLookUniforms();
}


static void renderFrame()
{
    if (glfwWindowShouldClose(gWindow))
    {
        shutdownAudio();
#ifdef __EMSCRIPTEN__
        emscripten_cancel_main_loop();
#endif
        glfwTerminate();
        return;
    }

        gTime = (float)glfwGetTime();
        float dt = gTime - gPrevTime;
        gPrevTime = gTime;
        if (dt > 0.1f) dt = 0.1f;

        int width, height, fbw, fbh;
        glfwGetWindowSize(gWindow, &width, &height);
        if (width <= 0 || height <= 0) { glfwPollEvents(); return; }
        glfwGetFramebufferSize(gWindow, &fbw, &fbh);
        gAspect = (float)width / (float)height;
        ar = (float)height / (float)width;

        double mouseX, mouseY;
        glfwGetCursorPos(gWindow, &mouseX, &mouseY);
        float mx = 2.0f * (float)mouseX / width - 1.0f;
        float my = 1.0f - 2.0f * (float)mouseY / height;

        bool mousePressed = glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        bool justClicked = mousePressed && !mouseWasPressed;
        mouseWasPressed = mousePressed;
        bool rmb = glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;

        if (glfwGetKey(gWindow, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(gWindow, true);

        // ---- game logic (unchanged flow) ----
        if (currentScene == JOURNEY && justClicked && gameState == WAITING && isHovered(defeatButton, mx, my))
        {
            gameState = SHOOTING;
            arrowAnimProgress = 0.0f;
            stopLaughSound();
            playArrowSound(); 
        }
        if (currentScene == INTRO && !transitionActive)
        {
            introProgress = min(introProgress + dt * 0.65f, 1.0f);
            if (justClicked && introProgress > 0.7f)
            {
                if (isHovered(yesButton, mx, my)) { transitionActive = true; nextScene = JOURNEY; transitionProgress = 0.0f; }
                else if (isHovered(noButton, mx, my)) { transitionActive = true; nextScene = EXITING; transitionProgress = 0.0f; }
            }
        }
        if (transitionActive)
        {
            transitionProgress += dt * transitionSpeed;
            if (transitionProgress >= 1.0f)
            {
                transitionProgress = 0.0f;
                currentScene = nextScene;
                transitionActive = false;
                if (currentScene == EXITING) glfwSetWindowShouldClose(gWindow, true);
                if (currentScene == JOURNEY) { cam.target = { 0, 1.9f, 0 }; cam.yaw = 0; cam.pitch = 0.10f; cam.dist = 12.5f; cam.free = false;playLaughSound(); }
            }
        }

        // ---- scene kind / look ----
        bool victoryScene = (currentScene == JOURNEY && gameState == VICTORY && victoryAnimTimer > 1.8f);
        if (currentScene == INTRO) gSceneKind = 0;
        else gSceneKind = victoryScene ? 2 : 1;
        static bool titleSongPlayed = false;
        if (gSceneKind == 2 && !titleSongPlayed)
        {
            titleSongPlayed = true;
            playTitleSong();           // plays once when the final scene opens
        }
        if (currentScene == JOURNEY && gameState == VICTORY)
        {
            victoryAnimTimer += dt;
            gRavanaSink = clamp01(victoryAnimTimer / 1.5f);
            if (frand() < dt * 40.0f && gRavanaSink < 1.0f)
                emit(0, gRavPos + V3{ frange(-1.5f, 1.5f), frange(0.5f, 3.5f), frange(-1, 1) }, randDir() * 4.0f, 1.0f, 0.07f, { 1.0f, 0.6f, 0.2f });
        }
        setLook(gSceneKind == 0 ? 1 : (gSceneKind == 2 ? 2 : 0));

        // ---- camera ----
        if (gSceneKind == 0)
        {
            cam.target = { 0, 5.5f, -6.0f };
            cam.yaw = sinf(gTime * 0.12f) * 0.55f;
            cam.pitch = 0.10f;
            cam.dist = 30.0f;
        }
        else
        {
            bool moved = false;
            if (fabsf(gScroll) > 0.01f) { cam.dist = max(2.5f, min(45.0f, cam.dist * powf(0.9f, gScroll))); gScroll = 0; moved = true; }
            if (rmb && gRmbPrev)
            {
                cam.yaw -= (float)(mouseX - gLastMX) * 0.005f;
                cam.pitch = max(-0.15f, min(1.3f, cam.pitch + (float)(mouseY - gLastMY) * 0.004f));
                moved = true;
            }
            float sp = 6.0f * dt * (cam.dist / 10.0f) * ((glfwGetKey(gWindow, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 3.0f : 1.0f);
            V3 fwd = { -sinf(cam.yaw), 0, -cosf(cam.yaw) }, rgt = { cosf(cam.yaw), 0, -sinf(cam.yaw) };
            if (glfwGetKey(gWindow, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(gWindow, GLFW_KEY_UP) == GLFW_PRESS) { cam.target = cam.target + fwd * sp; moved = true; }
            if (glfwGetKey(gWindow, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(gWindow, GLFW_KEY_DOWN) == GLFW_PRESS) { cam.target = cam.target - fwd * sp; moved = true; }
            if (glfwGetKey(gWindow, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(gWindow, GLFW_KEY_RIGHT) == GLFW_PRESS) { cam.target = cam.target + rgt * sp; moved = true; }
            if (glfwGetKey(gWindow, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(gWindow, GLFW_KEY_LEFT) == GLFW_PRESS) { cam.target = cam.target - rgt * sp; moved = true; }
            if (glfwGetKey(gWindow, GLFW_KEY_E) == GLFW_PRESS) { cam.target.y += sp; moved = true; }
            if (glfwGetKey(gWindow, GLFW_KEY_Q) == GLFW_PRESS) { cam.target.y -= sp; moved = true; }
            cam.target.x = max(-70.0f, min(70.0f, cam.target.x));
            cam.target.z = max(-26.0f, min(26.0f, cam.target.z));
            cam.target.y = max(0.3f, min(20.0f, cam.target.y));
            if (moved) cam.free = true;
            if (glfwGetKey(gWindow, GLFW_KEY_R) == GLFW_PRESS) cam.free = false;
            if (!cam.free)
            {
                float k = min(1.0f, dt * 3.0f);
                V3 tgt0 = (gSceneKind == 2) ? V3{ 0, 1.6f, 0 } : V3{ 0, 1.9f, 0 };
                cam.target = lerp3(cam.target, tgt0, k);
                cam.dist += ((gSceneKind == 2 ? 7.5f : 12.5f) - cam.dist) * k;
                cam.pitch += ((gSceneKind == 2 ? 0.05f : 0.10f) - cam.pitch) * k;
                float yawT = (gSceneKind == 2) ? sinf(gTime * 0.2f) * 0.6f : 0.0f;
                cam.yaw += (yawT - cam.yaw) * k;
            }
        }
        gLastMX = mouseX; gLastMY = mouseY; gRmbPrev = rmb;

        float shake = (gameState == EXPLODING && currentScene == JOURNEY) ? (1.0f - min(explosionAnimProgress, 1.0f)) * 0.12f : 0.0f;
        updateCamera(shake);

        // ---- particles + gameplay ----
        vector<Fire>* fires = (gSceneKind == 0) ? &introFires : &battleFires;
        static vector<Fire> allFires;
        allFires.clear();
        if (gSceneKind == 0) allFires = introFires;
        else
        {
            allFires = battleFires;
            if (gSceneKind == 2) allFires.insert(allFires.end(), victoryFires.begin(), victoryFires.end());
        }
        (void)fires;

        gBase = ident();
        if (gLaughTimer > 0.0f)
        {
            gLaughTimer -= dt;
            float elapsed = gLaughDur - gLaughTimer;
            gLaughAmt = clamp01(min(elapsed * 4.0f, gLaughTimer * 3.0f));  
        }
        else gLaughAmt = 0.0f;
        if (currentScene == JOURNEY) updateGameplay(dt, gTime);

        updateParticles(dt);
        emitFireSmoke(allFires, dt);
        if (gSceneKind == 0) emitFireworks(dt, { 0, 0, -8 }, 14.0f, 22.0f);
        if (gSceneKind == 2) { emitFireworks(dt, { 0, 0, -10 }, 16.0f, 18.0f);
            if (frand() < dt * 20.0f)
                emit(4, { frange(-8, 8) + cam.target.x, 12.0f, frange(-6, 6) + cam.target.z }, { frange(-0.3f, 0.3f), -frange(0.8f, 1.5f), 0 }, 9.0f, 0.07f,
                     (rand() % 2) ? V3{ 1.0f, 0.6f, 0.1f } : V3{ 1.0f, 0.8f, 0.2f }); }
        if (gSceneKind == 1 || gSceneKind == 2)
            if (frand() < dt * 25.0f)
                emit(1, cam.target + V3{ frange(-14, 14), frange(-1, 3), frange(-10, 8) }, { frange(-0.3f, 0.3f), frange(0.5f, 1.2f), frange(-0.3f, 0.3f) }, frange(3, 6), 0.05f, { 1.0f, 0.55f, 0.2f });

        selectLights(allFires, cam.target);

        // ---- shadow matrices ----
        V3 focus = (gSceneKind == 0) ? V3{ 0, 2, -4 } : V3{ 0, 1.5f, 0 };
        V3 lpos = focus + look.sunDir * 40.0f;
        gLVP = mul(orthoM(-18, 18, -18, 18, 1, 90), lookAtM(lpos, focus, { 0, 1, 0 }));

        // ---- render ----
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);

        if (currentScene != EXITING)
        {
            // shadow pass
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
            glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
            glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(progMain);
            glUniformMatrix4fv(L.lvp, 1, GL_FALSE, gLVP.m);
            glUniformMatrix4fv(L.vp, 1, GL_FALSE, gVP.m);
            glUniform1i(L.depthOnly, 1);
            glUniform1f(L.time, gTime);
            gShadowPass = true;
            renderWorld(gTime);
            gShadowPass = false;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        glViewport(0, 0, fbw, fbh);
        glClearColor(0.02f, 0.01f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (currentScene != EXITING)
        {
            // sky
            glDisable(GL_DEPTH_TEST);
            glUseProgram(progSky);
            glUniform3f(SL.right, camRight.x, camRight.y, camRight.z);
            glUniform3f(SL.up, camUp.x, camUp.y, camUp.z);
            glUniform3f(SL.fwd, camFwd.x, camFwd.y, camFwd.z);
            glUniform1f(SL.tanH, tanf(FOV * 0.5f));
            glUniform1f(SL.asp, gAspect);
            glUniform1f(SL.time, gTime);
            glUniform3f(SL.sunDir, look.sunDir.x, look.sunDir.y, look.sunDir.z);
            glUniform3f(SL.sunCol, look.sunCol.x * 0.7f, look.sunCol.y * 0.7f, look.sunCol.z * 0.7f);
            glUniform3f(SL.hor, look.hor.x, look.hor.y, look.hor.z);
            glUniform3f(SL.mid, look.mid.x, look.mid.y, look.mid.z);
            glUniform3f(SL.top, look.top.x, look.top.y, look.top.z);
            glUniform1f(SL.stars, look.stars);
            glUniform1i(SL.moon, look.moon);
            glUniform3f(SL.moonDir, look.moonDir.x, look.moonDir.y, look.moonDir.z);
            glUniform3f(SL.glowDir, look.glowDir.x, look.glowDir.y, look.glowDir.z);
            glUniform3f(SL.glowCol, look.glowCol.x, look.glowCol.y, look.glowCol.z);
            glBindVertexArray(gSkyVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glEnable(GL_DEPTH_TEST);

            // world
            glUseProgram(progMain);
            glUniform1i(L.depthOnly, 0);
            glUniform1i(L.shadowOn, 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, shadowTex);
            setMainUniformsPerFrame();
            gBase = ident();
            renderWorld(gTime);

            // halo behind Rama in victory
            glEnable(GL_BLEND);
            renderParticles(allFires);

            if (gSceneKind == 2)
            {
                // golden halo glow
                vector<float> add;
                float pul = 0.85f + 0.15f * sinf(gTime * 2.0f);
                pushBillboard(add, gHeadHalo, 2.4f, { 1.0f, 0.75f, 0.3f }, 0.35f * pul);
                pushBillboard(add, gHeadHalo, 1.2f, { 1.0f, 0.9f, 0.6f }, 0.35f * pul);
                glUseProgram(progPart);
                glUniformMatrix4fv(partVPLoc, 1, GL_FALSE, gVP.m);
                glDepthMask(GL_FALSE);
                drawParticleBatch(add, true);
                glDepthMask(GL_TRUE);
            }
            else if (gSceneKind == 1 && gHeadHalo.y > -50)
            {
                vector<float> add;
                float pul = 0.8f + 0.2f * sinf(gTime * 6.0f);
                pushBillboard(add, gHeadHalo, 0.75f, { 1.0f, 0.75f, 0.2f }, 0.35f * pul);
                glUseProgram(progPart);
                glUniformMatrix4fv(partVPLoc, 1, GL_FALSE, gVP.m);
                glDepthMask(GL_FALSE);
                drawParticleBatch(add, true);
                glDepthMask(GL_TRUE);
            }
        }

        // ---- UI ----
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        uiV.clear();
        if (currentScene != EXITING) drawVignette();
        if (currentScene == INTRO) drawIntroUI(mx, my);
        else if (currentScene == JOURNEY)
        {
            if (gSceneKind == 2) drawVictoryUI();
            else drawJourneyUI(mx, my);
        }
        if (transitionActive)
        {
            float fade = 1.0f - fabsf(2.0f * transitionProgress - 1.0f);
            uVGrad(-1, -1, 1, 1, { 0, 0, 0 }, { 0, 0, 0 }, fade, fade);
        }
        glUseProgram(progUI);
        glBindVertexArray(gUiVAO);
        glBindBuffer(GL_ARRAY_BUFFER, gUiVBO);
        glBufferData(GL_ARRAY_BUFFER, uiV.size() * sizeof(UVertex), uiV.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)uiV.size());
        glEnable(GL_DEPTH_TEST);

        glfwSwapBuffers(gWindow);
        glfwPollEvents();
    
}

int main()
{
    if (!glfwInit()) { cout << "GLFW initialization failed!" << endl; return -1; }
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
#endif

    gWindow = glfwCreateWindow(1280, 800, "ANTAR VIJAY - The Victory Within", NULL, NULL);
    if (!gWindow) { cout << "Window creation failed!" << endl; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(gWindow);
    glfwSwapInterval(1);
    glfwSetScrollCallback(gWindow, scrollCallback);
#ifndef __EMSCRIPTEN__
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { cout << "GLAD initialization failed!" << endl; glfwTerminate(); return -1; }
#endif

    progMain = createProgram(mainVS, mainFS);
    progSky = createProgram(skyVS, skyFS);
    progPart = createProgram(partVS, partFS);
    progUI = createProgram(uiVS, uiFS);
    fetchLocs();

    // meshes
    gSphere = makeSphere(28, 18);
    gTube = makeTube(20);
    gBox = makeBox();
    gTorus = makeTorus(0.06f, 36, 10);
    gTorusFat = makeTorus(0.14f, 32, 12);
    gCloth = makeCloth(14, 6);
    gQuad = makeQuadXZ();
    gTerrain = makeTerrain();
    initMaterials();
    buildBattle();
    buildVictory();
    buildIntro();
    initAudio();

    // particle buffers
    glGenVertexArrays(1, &partVAO);
    glGenBuffers(1, &partVBO);
    glBindVertexArray(partVAO);
    glBindBuffer(GL_ARRAY_BUFFER, partVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, (void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 36, (void*)12); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 36, (void*)28); glEnableVertexAttribArray(2);

    // ui buffers
    glGenVertexArrays(1, &gUiVAO);
    glGenBuffers(1, &gUiVBO);
    glBindVertexArray(gUiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gUiVBO);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UVertex), (void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(UVertex), (void*)(2 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(UVertex), (void*)(5 * sizeof(float))); glEnableVertexAttribArray(2);
    uiV.reserve(600000);

    // sky: dummy VAO
    glGenVertexArrays(1, &gSkyVAO);

    // shadow map
    glGenFramebuffers(1, &shadowFBO);
    glGenTextures(1, &shadowTex);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_SIZE, SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
#ifdef __EMSCRIPTEN__
    // OpenGL ES 3.0 uses glDrawBuffers (not desktop glDrawBuffer).
    const GLenum noColorBuffers[1] = { GL_NONE };
    glDrawBuffers(1, noColorBuffers);
#else
    glDrawBuffer(GL_NONE);
#endif
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

#ifndef __EMSCRIPTEN__
    // Multisampling is enabled by the desktop GLFW window hint; GLES/WebGL
    // does not expose GL_MULTISAMPLE as an enable/disable capability.
    glEnable(GL_MULTISAMPLE);
#endif
    srand(1234);

    gLastMX = gLastMY = 0.0;
    gRmbPrev = false;
    gPrevTime = 0.0f;

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(renderFrame, 0, 1);
    return 0;
#else
    while (!glfwWindowShouldClose(gWindow)) renderFrame();
    shutdownAudio();
    glfwTerminate();
    return 0;
#endif
}
