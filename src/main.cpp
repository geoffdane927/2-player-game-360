#include <xtl.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <xaudio2.h>
#include <xavatar.h>
#include <xgraphics.h>
#include <xnamath.h>
#include "textures.h"

// SplitFire 360 - compact, asset-free local multiplayer shooter.
static IDirect3D9* g_d3d = NULL;
static IXAudio2* g_audio=NULL;
static IXAudio2MasteringVoice* g_masterVoice=NULL;
static IXAudio2SourceVoice* g_musicVoice=NULL;
static IXAudio2SourceVoice* g_spellVoice=NULL;
static BYTE* g_musicData=NULL;
static BYTE* g_spellData=NULL;
static DWORD g_musicBytes=0,g_spellBytes=0;
static WAVEFORMATEX g_musicFormat,g_spellFormat;
static IDirect3DDevice9* g_dev = NULL;
static IDirect3DVertexShader9* g_vertexShader=NULL;
static IDirect3DPixelShader9* g_pixelShader=NULL;
static IDirect3DPixelShader9* g_texturePixelShader=NULL;
static IDirect3DTexture9* g_wallTexture=NULL;
static IDirect3DTexture9* g_floorTexture=NULL;
static IDirect3DVertexDeclaration9* g_vertexDecl=NULL;
static IDirect3DSurface9* g_avatarRenderSurface=NULL;
static IDirect3DSurface9* g_avatarDepthSurface=NULL;
static IDirect3DTexture9* g_avatarTexture[2]={NULL,NULL};
static int g_avatarTextureReady[2]={0,0};
static LPXAVATARRENDERER g_avatarRenderer[2]={NULL,NULL};
static XAVATAR_METADATA g_avatarMetadata[2];
static int g_avatarSystemInitialized=0;
static const int AVATAR_TARGET_WIDTH=1280;
static const int AVATAR_TARGET_HEIGHT=256;
static const char* g_vsSource =
 "struct VS_IN { float4 Pos : POSITION; float4 Col : COLOR0; float2 UV : TEXCOORD0; };\n"
 "struct VS_OUT { float4 Pos : POSITION; float4 Col : TEXCOORD0; float2 UV : TEXCOORD1; };\n"
 "VS_OUT main(VS_IN i) { VS_OUT o; o.Pos=i.Pos; o.Col=i.Col; o.UV=i.UV; return o; }\n";
static const char* g_psSource =
 "float4 main(float4 color : TEXCOORD0, float2 uv : TEXCOORD1) : COLOR0 { return color; }\n";
static const char* g_texturePsSource =
 "sampler2D Tex : register(s0);\n"
 "float4 main(float4 color : TEXCOORD0, float2 uv : TEXCOORD1) : COLOR0 { return tex2D(Tex,uv)*color; }\n";
static HRESULT Init2DRenderer() {
 ID3DXBuffer* code=NULL;
 ID3DXBuffer* errors=NULL;
 HRESULT hr;
 static const D3DVERTEXELEMENT9 decl[] = {
  {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
  {0,16,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0},
  {0,32,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0},
  D3DDECL_END()
 };
 hr=D3DXCompileShader(g_vsSource,(UINT)strlen(g_vsSource),NULL,NULL,"main","vs_2_0",0,&code,&errors,NULL);
 if(FAILED(hr)) {
  if(errors) { OutputDebugStringA((const char*)errors->GetBufferPointer()); errors->Release(); }
  OutputDebugStringA("SplitFire360: vertex shader compilation failed\n");
  return hr;
 }
 if(errors) { errors->Release(); errors=NULL; }
 hr=g_dev->CreateVertexShader((const DWORD*)code->GetBufferPointer(),&g_vertexShader);
 code->Release(); code=NULL;
 if(FAILED(hr)) { OutputDebugStringA("SplitFire360: CreateVertexShader failed\n"); return hr; }
 hr=D3DXCompileShader(g_psSource,(UINT)strlen(g_psSource),NULL,NULL,"main","ps_2_0",0,&code,&errors,NULL);
 if(FAILED(hr)) {
  if(errors) { OutputDebugStringA((const char*)errors->GetBufferPointer()); errors->Release(); }
  OutputDebugStringA("SplitFire360: pixel shader compilation failed\n");
  return hr;
 }
 if(errors) { errors->Release(); errors=NULL; }
 hr=g_dev->CreatePixelShader((const DWORD*)code->GetBufferPointer(),&g_pixelShader);
 code->Release(); code=NULL;
 if(FAILED(hr)) { OutputDebugStringA("SplitFire360: CreatePixelShader failed\n"); return hr; }
 hr=D3DXCompileShader(g_texturePsSource,(UINT)strlen(g_texturePsSource),NULL,NULL,"main","ps_2_0",0,&code,&errors,NULL);
 if(FAILED(hr)) { if(errors) { OutputDebugStringA((const char*)errors->GetBufferPointer()); errors->Release(); } OutputDebugStringA("SplitFire360: texture pixel shader compilation failed\\n"); return hr; }
 if(errors) { errors->Release(); errors=NULL; }
 hr=g_dev->CreatePixelShader((const DWORD*)code->GetBufferPointer(),&g_texturePixelShader);
 code->Release(); code=NULL;
 if(FAILED(hr)) { OutputDebugStringA("SplitFire360: CreateTexturePixelShader failed\\n"); return hr; }
 hr=g_dev->CreateVertexDeclaration(decl,&g_vertexDecl);
 if(FAILED(hr)) { OutputDebugStringA("SplitFire360: CreateVertexDeclaration failed\n"); return hr; }
 return S_OK;
}
static void Bind2DRenderer() {
 // AvatarRenderer changes the D3D viewport while drawing into its off-screen
 // target. Always restore the full game viewport before issuing 2D batches.
 D3DVIEWPORT9 viewport;
 viewport.X=0; viewport.Y=0;
 viewport.Width=1280; viewport.Height=720;
 viewport.MinZ=0.0f; viewport.MaxZ=1.0f;
 g_dev->SetViewport(&viewport);
 g_dev->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
 g_dev->SetVertexShader(g_vertexShader);
 g_dev->SetPixelShader(g_pixelShader);
 g_dev->SetVertexDeclaration(g_vertexDecl);
 g_dev->SetRenderState(D3DRS_VIEWPORTENABLE,FALSE);
 g_dev->SetRenderState(D3DRS_ZENABLE,FALSE);
 g_dev->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
 g_dev->SetRenderState(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_ALL);
 g_dev->SetTexture(0,NULL);
 g_dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
}
static const int SCREEN_W = 1280, SCREEN_H = 720;
static const float PI = 3.1415926535f;
static const int MAP_W = 16, MAP_H = 16;
static char g_map[MAP_H][MAP_W+1] = {
 "################",
 "#..............#",
 "#..##.....##...#",
 "#..............#",
 "#.....#........#",
 "#.....#..###...#",
 "#..............#",
 "#..###.........#",
 "#..............#",
 "#.........##...#",
 "#.........##...#",
 "#..............#",
 "#...##.........#",
 "#..............#",
 "#..............#",
 "################"
};
static const char* g_maps[3][MAP_H] = {
 {
 "################","#..............#","#..##.....##...#","#..............#",
 "#.....#........#","#.....#..###...#","#..............#","#..###.........#",
 "#..............#","#.........##...#","#.........##...#","#..............#",
 "#...##.........#","#..............#","#..............#","################"
 },
 {
 "################","#..............#","#.####....####.#","#..............#",
 "####..######..##","#..............#","#..##......##..#","#..##......##..#",
 "#..............#","#.####....####.#","#..............#","####..######..##",
 "#..............#","#.####....####.#","#..............#","################"
 },
 {
 "################","#..............#","#..#..##..#....#","#..............#",
 "#.##......##...#","#..............#","#....####......#","#..............#",
 "#......##....#.#","#..............#","#...##......##.#","#..............#",
 "#....#..##..#...#","#..............#","#..............#","################"
 }
};
enum { STATE_MAIN_MENU=0, STATE_MAP_SELECT=1, STATE_MAP_EDITOR=2, STATE_WEAPON_SELECT=3, STATE_MATCH=4 };
static int g_state=STATE_MAIN_MENU;
static int g_menuChoice=0, g_mapChoice=0;
static int g_editorX=1, g_editorY=1;
static int g_customMapReady=0;
static char g_customMap[MAP_H][MAP_W+1];

enum { ELEMENT_FIRE=0,ELEMENT_WATER,ELEMENT_EARTH,ELEMENT_AIR,ELEMENT_LIGHTNING,ELEMENT_ICE,ELEMENT_NATURE,ELEMENT_SHADOW,ELEMENT_COUNT };
enum { WILD_NONE=0,WILD_OVERCHARGE,WILD_SPLIT,WILD_HEAVY,WILD_RAPID,WILD_PIERCE,WILD_FAN,WILD_RICOCHET,WILD_TWIN,WILD_VOLATILE,WILD_LONGSHOT,WILD_COMPACT,WILD_ECHO,WILD_COUNT };
struct Player { float x,y,angle;int hp,ammo,reserve,mode,ready,alive;DWORD nextShot,respawnAt,reloadAt;int reloading,draftPending,craftSlot,attackType,elementType,wildcardType,maxHp,freeze,slow;int burn,root,shock,marked;DWORD burnNext;float damageMult,moveMult,fireMult;DWORD lastRegen; };
struct Projectile { float x,y,vx,vy,radius;int owner,damage,element,attack,active,wildcard,pierced,bounces,echoed;DWORD born,life; };

struct Pad {
 XINPUT_STATE state;
 WORD oldButtons;
};
static Player g_p[2];
static Pad g_pad[2];
static DWORD g_lastTick=0;
struct Mine { float x,y; int owner,damage,active; DWORD born; };
static DWORD g_rng=0x51f15e3d;
static Projectile g_projectiles[64];

struct Vtx { float x,y,z,w; float r,g,b,a; float u,v; };
// Keep DrawPrimitiveUP batches small. The Mode 7 floor/ceiling can cover
// almost the entire split-screen view; submitting ~86k vertices in one UP
// call is unnecessarily risky on the Xbox 360 D3D9 driver.
static const int TEX_BATCH_CAPACITY=12000;
static Vtx g_texVerts[TEX_BATCH_CAPACITY];
static int g_texVertCount=0;
static IDirect3DTexture9* g_batchTexture=NULL;
static const int COLOR_BATCH_CAPACITY=8192;
static Vtx g_colorVerts[COLOR_BATCH_CAPACITY];
static int g_colorVertCount=0;
static void FlushTextureBatch(IDirect3DTexture9* texture);
static void FlushColorBatch(void) {
 if(g_colorVertCount<=0)return;
 g_dev->SetPixelShader(g_pixelShader);
 g_dev->SetTexture(0,NULL);
 g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST,(UINT)(g_colorVertCount/3),g_colorVerts,sizeof(Vtx));
 g_colorVertCount=0;
}
static void AddColorTriangle(float x0,float y0,float x1,float y1,float x2,float y2,DWORD c) {
 if(g_colorVertCount+3>COLOR_BATCH_CAPACITY)FlushColorBatch();
 float r=((c>>16)&255)/255.0f,g=((c>>8)&255)/255.0f,b=(c&255)/255.0f,a=((c>>24)&255)/255.0f;
 Vtx v0={x0,y0,0,1,r,g,b,a,0,0},v1={x1,y1,0,1,r,g,b,a,0,0},v2={x2,y2,0,1,r,g,b,a,0,0};
 g_colorVerts[g_colorVertCount++]=v0;g_colorVerts[g_colorVertCount++]=v1;g_colorVerts[g_colorVertCount++]=v2;
}
static void Rect(float x,float y,float w,float h,DWORD c) {
 if(g_colorVertCount+6>COLOR_BATCH_CAPACITY)FlushColorBatch();
 float r=((c>>16)&255)/255.0f,g=((c>>8)&255)/255.0f,b=(c&255)/255.0f,a=((c>>24)&255)/255.0f;
 Vtx v0={x,y,0,1,r,g,b,a,0,0},v1={x+w,y,0,1,r,g,b,a,0,0};
 Vtx v2={x,y+h,0,1,r,g,b,a,0,0},v3={x+w,y+h,0,1,r,g,b,a,0,0};
 g_colorVerts[g_colorVertCount++]=v0;g_colorVerts[g_colorVertCount++]=v1;g_colorVerts[g_colorVertCount++]=v2;
 g_colorVerts[g_colorVertCount++]=v2;g_colorVerts[g_colorVertCount++]=v1;g_colorVerts[g_colorVertCount++]=v3;
}
static DWORD Shade(DWORD c,float k) {
 int r=(int)(((c>>16)&255)*k), g=(int)(((c>>8)&255)*k), b=(int)((c&255)*k);
 if(r>255)r=255; if(g>255)g=255; if(b>255)b=255;
 return 0xff000000 | (r<<16) | (g<<8) | b;
}
static void LoadMap(int index) {
 int y;
 if(index<0 || index>2)index=0;
 for(y=0;y<MAP_H;y++) {
  memcpy(g_map[y],g_maps[index][y],MAP_W);
  g_map[y][MAP_W]=0;
 }
}
static void SaveCustomMap() {
 memcpy(g_customMap,g_map,sizeof(g_customMap));
 g_customMapReady=1;
}
static void LoadCustomMap() {
 if(g_customMapReady)memcpy(g_map,g_customMap,sizeof(g_map));
}
static void ResetCustomMap() {
 int x,y;
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++)
  g_map[y][x]=(x==0||y==0||x==MAP_W-1||y==MAP_H-1)?'#':'.';
 SaveCustomMap();
}
static int IsWall(int x,int y) {
 if(x<0||y<0||x>=MAP_W||y>=MAP_H) return 1;
 return g_map[y][x]=='#';
}
static float NormAngle(float a) {
 while(a>PI) a-=2.0f*PI;
 while(a<-PI) a+=2.0f*PI;
 return a;
}
static int HitWall(float x,float y) {
 return IsWall((int)floorf(x),(int)floorf(y));
}
static void ResetPlayer(int n){Player* p=&g_p[n];p->x=n==0?1.5f:14.5f;p->y=n==0?1.5f:14.5f;p->angle=n==0?0.65f:-2.5f;p->hp=p->maxHp>0?p->maxHp:100;p->alive=1;p->ammo=5;p->reserve=999;p->reloading=0;p->reloadAt=0;p->nextShot=0;p->draftPending=0;p->craftSlot=0;p->lastRegen=GetTickCount();}
static void InitGame(){int i;for(i=0;i<2;i++){ZeroMemory(&g_p[i],sizeof(Player));g_p[i].mode=0;g_p[i].ready=0;g_p[i].damageMult=1;g_p[i].moveMult=1;g_p[i].fireMult=1;g_p[i].maxHp=100;g_p[i].attackType=ELEMENT_FIRE;g_p[i].elementType=ELEMENT_FIRE;g_p[i].wildcardType=WILD_NONE;ResetPlayer(i);}g_state=STATE_MAIN_MENU;g_menuChoice=0;g_mapChoice=0;g_rng=GetTickCount()^0x51f15e3d;ResetCustomMap();LoadMap(0);ZeroMemory(g_projectiles,sizeof(g_projectiles));}
static void StartNewRun(){int i;for(i=0;i<2;i++){int mode=g_p[i].mode;ZeroMemory(&g_p[i],sizeof(Player));g_p[i].mode=mode;g_p[i].damageMult=1;g_p[i].moveMult=1;g_p[i].fireMult=1;g_p[i].maxHp=100;g_p[i].attackType=ELEMENT_FIRE;g_p[i].elementType=ELEMENT_FIRE;g_p[i].wildcardType=WILD_NONE;ResetPlayer(i);}ZeroMemory(g_projectiles,sizeof(g_projectiles));}
static int Pressed(int n, WORD mask) {
 return (g_pad[n].state.Gamepad.wButtons & mask) && !(g_pad[n].oldButtons & mask);
}
static int PlayersSignedIn(void) {
 return XUserGetSigninState(0)!=eXUserSigninState_NotSignedIn &&
        XUserGetSigninState(1)!=eXUserSigninState_NotSignedIn;
}
static int PressA(int n) { return Pressed(n,XINPUT_GAMEPAD_A); }
static int PressB(int n) { return Pressed(n,XINPUT_GAMEPAD_B); }
static int PressX(int n) { return Pressed(n,XINPUT_GAMEPAD_X); }
static int PressY(int n) { return Pressed(n,XINPUT_GAMEPAD_Y); }
static int TriggerDown(int n) { return g_pad[n].state.Gamepad.bRightTrigger>35; }
static void ReadPads() {
 int i;
 for(i=0;i<2;i++) {
  g_pad[i].oldButtons=g_pad[i].state.Gamepad.wButtons;
  ZeroMemory(&g_pad[i].state,sizeof(XINPUT_STATE));
  // Xbox 360 XDK exposes the controller by user index, not an XDEVICE handle.
  // A disconnected controller simply returns a nonzero status and stays neutral.
  XInputGetState((DWORD)i,&g_pad[i].state);
 }
}
static int WeaponMag(int w){return 5;}static DWORD WeaponDelay(int w){return 420;}static void StartReload(Player* p,DWORD now){if(!p->reloading&&p->ammo<5&&p->reserve>0){p->reloading=1;p->reloadAt=now+1100;}}static void UpdateReload(Player* p,DWORD now){if(p->reloading&&(LONG)(now-p->reloadAt)>=0){int need=5-p->ammo;if(need>p->reserve)need=p->reserve;p->ammo+=need;p->reserve-=need;p->reloading=0;}}static float RayDistance(float x,float y,float a,int* wallType) {
 float dx=cosf(a),dy=sinf(a);
 int mapX=(int)floorf(x),mapY=(int)floorf(y);
 float deltaX=(dx==0)?1e30f:fabsf(1.0f/dx);
 float deltaY=(dy==0)?1e30f:fabsf(1.0f/dy);
 int stepX,stepY,side=0,steps=0;
 float sideX,sideY;
 if(dx<0){stepX=-1;sideX=(x-mapX)*deltaX;}else{stepX=1;sideX=(mapX+1.0f-x)*deltaX;}
 if(dy<0){stepY=-1;sideY=(y-mapY)*deltaY;}else{stepY=1;sideY=(mapY+1.0f-y)*deltaY;}
 while(steps++<MAP_W+MAP_H+4) {
  if(sideX<sideY){sideX+=deltaX;mapX+=stepX;side=0;}
  else{sideY+=deltaY;mapY+=stepY;side=1;}
  if(IsWall(mapX,mapY))break;
 }
 if(steps>=MAP_W+MAP_H+4) {
  if(wallType)*wallType=0;
  return 0.05f;
 }
 if(wallType)*wallType=side;
 if(side==0)return (mapX-x+(1-stepX)*0.5f)/((fabsf(dx)<0.0001f)?0.0001f:dx);
 return (mapY-y+(1-stepY)*0.5f)/((fabsf(dy)<0.0001f)?0.0001f:dy);
}
static int CanSee(Player* a,Player* b) {
 float dx=b->x-a->x,dy=b->y-a->y;
 float d=sqrtf(dx*dx+dy*dy);
 float wall=RayDistance(a->x,a->y,atan2f(dy,dx),NULL);
 return d<wall+0.02f;
}
static const char* g_elementNames[ELEMENT_COUNT]={"FIRE","WATER","EARTH","AIR","LIGHTNING","ICE","NATURE","SHADOW"};
static const char* g_attackNames[ELEMENT_COUNT]={"FIREBALL","WATER STREAM","EARTH SHOTGUN","WIND DISC","LIGHTNING LASER","ICE SHARD","THORN BURST","VOID ORB"};
static const char* g_attackDesc[ELEMENT_COUNT]={"Fireball with an impact flare; medium speed and bonus impact damage","Rapid stream of narrow droplets, short range and fast cadence","Five-pellet spread, devastating up close and weak at range","Fast crescent disc, wide hitbox and one wall ricochet","Very fast razor-thin laser bolt with high impact damage and a slow firing cadence","Accurate shard, freezes through its element payload","Three thorn darts in a tight fan, reliable mid-range pattern","Slow void orb, large hitbox and moderate damage"};
static const char* g_elementDesc[ELEMENT_COUNT]={"Burning payload: adds direct damage on impact","Soaking payload: reduces target movement speed briefly","Impact payload: knocks target backward on hit","Gale payload: pushes targets on impact","Shock payload: adds bonus direct damage","Frost payload: freezes target briefly","Life payload: restores a small amount of your health on hit","Void payload: steals a portion of the damage dealt"};
static const char* g_wildNames[WILD_COUNT]={"NONE","OVERCHARGE","SPLIT SHOT","HEAVY CORE","RAPID CAST","PIERCING","FAN CAST","RICOCHET","TWIN CAST","VOLATILE","LONGSHOT","COMPACT","ECHO"};
static const char* g_wildDesc[WILD_COUNT]={"No modifier or penalty","20% more damage, but 20% slower shots","Adds two extra projectiles; each deals 60% less damage","30% larger hitbox, but 25% slower and 10% less damage","30% faster firing, but 30% less damage","Passes through one wall tile; 30% less damage","Three-shot fan; each projectile deals 70% less damage","Bounces off one wall once; 20% less damage and 15% slower","Fires a paired shot; 25% less damage and 20% longer cooldown","Adds 2 impact damage; 25% less direct damage and 20% slower shots","20% faster and 15% more damage, but 25% smaller hitbox","25% smaller hitbox and 15% faster, but 20% less damage","Repeats a half-strength delayed echo; 40% less primary damage"};
static DWORD ElementColor(int e){static const DWORD c[ELEMENT_COUNT]={0xffff7138,0xff42c9f5,0xffb58a58,0xffd9efff,0xffffff45,0xff8be7ff,0xff69d66b,0xffb56bdf};return c[(e+ELEMENT_COUNT)%ELEMENT_COUNT];}
static const char* CraftName(Player* p){if(p->attackType==ELEMENT_WATER&&p->elementType==ELEMENT_FIRE)return "FIRE BREATH";if(p->attackType==ELEMENT_FIRE&&p->elementType==ELEMENT_WATER)return "WATER BALL";return g_attackNames[p->attackType];}
static void FinishCraft(Player* p){p->draftPending=0;p->alive=1;p->hp=p->maxHp>0?p->maxHp:100;p->x=p==&g_p[0]?1.5f:14.5f;p->y=p==&g_p[0]?1.5f:14.5f;p->ammo=5;p->reloading=0;p->nextShot=0;p->freeze=0;p->slow=0;p->burn=0;p->root=0;p->shock=0;p->marked=0;}
static void CraftInput(Player* p,int n){if(Pressed(n,XINPUT_GAMEPAD_DPAD_LEFT))p->craftSlot=(p->craftSlot+2)%3;if(Pressed(n,XINPUT_GAMEPAD_DPAD_RIGHT))p->craftSlot=(p->craftSlot+1)%3;if(Pressed(n,XINPUT_GAMEPAD_DPAD_UP)||Pressed(n,XINPUT_GAMEPAD_DPAD_DOWN)){int d=Pressed(n,XINPUT_GAMEPAD_DPAD_UP)?1:-1;if(p->craftSlot==0)p->attackType=(p->attackType+d+ELEMENT_COUNT)%ELEMENT_COUNT;else if(p->craftSlot==1)p->elementType=(p->elementType+d+ELEMENT_COUNT)%ELEMENT_COUNT;else p->wildcardType=(p->wildcardType+d+WILD_COUNT)%WILD_COUNT;}if(PressA(n))FinishCraft(p);}
static void Damage(Player* p,int amount,DWORD now){p->hp-=amount;if(p->hp<=0){p->hp=0;p->alive=0;p->draftPending=1;p->craftSlot=0;}}
static void SpawnProjectile(Player* p,int n,DWORD now,float angle,float speed,float radius,int damage,int element,int attack,int life,int wildcard){int i;for(i=0;i<64;i++)if(!g_projectiles[i].active){Projectile* q=&g_projectiles[i];q->x=p->x+cosf(angle)*.28f;q->y=p->y+sinf(angle)*.28f;q->vx=cosf(angle)*speed;q->vy=sinf(angle)*speed;q->radius=radius;q->damage=damage;q->element=element;q->attack=attack;q->owner=n;q->born=now;q->life=(DWORD)life;q->wildcard=wildcard;q->pierced=0;q->bounces=0;q->echoed=0;q->active=1;break;}}
static void Shoot(int n,DWORD now){
 Player* p=&g_p[n];if(!p->alive||p->draftPending||p->reloading||(LONG)(now-p->nextShot)<0)return;if(p->ammo<=0){StartReload(p,now);return;}if(p->freeze>0)return;p->ammo--;
 if(g_spellVoice){g_spellVoice->Stop(0);g_spellVoice->FlushSourceBuffers();XAUDIO2_BUFFER sb;ZeroMemory(&sb,sizeof(sb));sb.AudioBytes=g_spellBytes;sb.pAudioData=g_spellData;sb.Flags=XAUDIO2_END_OF_STREAM;g_spellVoice->SubmitSourceBuffer(&sb,NULL);g_spellVoice->Start(0);}
 int a=p->attackType,e=p->elementType,w=p->wildcardType;float speed=6,radius=.15f,cooldown=420;int damage=18,life=1600;
 switch(a){case ELEMENT_FIRE:speed=5.5f;radius=.19f;damage=18;cooldown=460;life=1700;break;case ELEMENT_WATER:speed=10;radius=.075f;damage=7;cooldown=125;life=700;break;case ELEMENT_EARTH:speed=8;radius=.085f;damage=8;cooldown=650;life=850;break;case ELEMENT_AIR:speed=8.5f;radius=.18f;damage=14;cooldown=390;life=1500;break;case ELEMENT_LIGHTNING:speed=25;radius=.035f;damage=22;cooldown=680;life=900;break;case ELEMENT_ICE:speed=7;radius=.13f;damage=16;cooldown=440;life=1500;break;case ELEMENT_NATURE:speed=7;radius=.10f;damage=13;cooldown=390;life=1500;break;case ELEMENT_SHADOW:speed=4.5f;radius=.22f;damage=21;cooldown=600;life=1900;break;}
 if(e==ELEMENT_FIRE)damage+=2;if(e==ELEMENT_LIGHTNING)damage+=2;
 if(w==WILD_OVERCHARGE){damage=(int)(damage*1.20f);speed*=.80f;}if(w==WILD_SPLIT)damage=(int)(damage*.40f);
 if(w==WILD_HEAVY){radius*=1.30f;speed*=.75f;damage=(int)(damage*.90f);}if(w==WILD_RAPID){damage=(int)(damage*.70f);cooldown*=.70f;}
 if(w==WILD_PIERCE)damage=(int)(damage*.70f);if(w==WILD_FAN)damage=(int)(damage*.30f);
 if(w==WILD_RICOCHET){damage=(int)(damage*.80f);speed*=.85f;}if(w==WILD_TWIN){damage=(int)(damage*.75f);cooldown*=1.20f;}
 if(w==WILD_VOLATILE){damage=(int)(damage*.75f);speed*=.80f;}if(w==WILD_LONGSHOT){damage=(int)(damage*1.15f);radius*=.75f;speed*=1.20f;}
 if(w==WILD_COMPACT){damage=(int)(damage*.80f);radius*=.75f;speed*=1.15f;}if(w==WILD_ECHO)damage=(int)(damage*.60f);
 p->nextShot=now+(DWORD)(cooldown/p->fireMult);
 if(a==ELEMENT_EARTH){int j;for(j=0;j<5;j++){float spread=((float)j-2)*.095f;SpawnProjectile(p,n,now,p->angle+spread,speed,radius,damage,e,a,life,w);}}
 else if(a==ELEMENT_NATURE||w==WILD_SPLIT||w==WILD_FAN||w==WILD_TWIN){float spread=a==ELEMENT_NATURE?.12f:(w==WILD_FAN?.22f:.10f);int count=(a==ELEMENT_NATURE||w==WILD_FAN||w==WILD_SPLIT)?3:2;int j;for(j=0;j<count;j++){float off=count==2?(j==0?-.07f:.07f):((float)j-1)*spread;SpawnProjectile(p,n,now,p->angle+off,speed,radius,damage,e,a,life,w);}}
 else SpawnProjectile(p,n,now,p->angle,speed,radius,damage,e,a,life,w);
}

static void UpdatePlayer(int n,DWORD now,float dt){Player* p=&g_p[n];XINPUT_GAMEPAD* pad=&g_pad[n].state.Gamepad;if(g_state==STATE_WEAPON_SELECT){if(PressY(n))p->mode=1-p->mode;if(PressA(n))p->ready=1;return;}if(g_state!=STATE_MATCH)return;if(!p->alive){if(p->draftPending)CraftInput(p,n);return;}if(PressY(n))p->mode=1-p->mode;if(p->freeze>0)p->freeze--;if(p->slow>0)p->slow--;if(p->root>0)p->root--;if(p->shock>0)p->shock--;if(p->marked>0)p->marked--;if(p->burn>0&&(LONG)(now-p->burnNext)>=0){p->burn--;p->burnNext=now+350;Damage(p,3,now);}if(PressB(n))StartReload(p,now);UpdateReload(p,now);float lx=pad->sThumbLX/32767.0f,ly=pad->sThumbLY/32767.0f,rx=pad->sThumbRX/32767.0f,ry=pad->sThumbRY/32767.0f;if(fabsf(lx)<.18f)lx=0;if(fabsf(ly)<.18f)ly=0;if(fabsf(rx)<.22f&&fabsf(ry)<.22f){rx=0;ry=0;}float nx,ny,slow=p->slow?.65f:1.0f;if(p->mode==0){p->angle=NormAngle(p->angle+rx*2.8f*dt);nx=p->x+(cosf(p->angle)*ly-sinf(p->angle)*lx)*3.2f*dt*slow;ny=p->y+(sinf(p->angle)*ly+cosf(p->angle)*lx)*3.2f*dt*slow;}else{if(rx!=0||ry!=0)p->angle=atan2f(-ry,rx);nx=p->x+lx*3.2f*dt*slow;ny=p->y-ly*3.2f*dt*slow;}if(p->freeze>0||p->root>0||p->shock>0){nx=p->x;ny=p->y;}if(!HitWall(nx+((nx>p->x)?.20f:-.20f),p->y))p->x=nx;if(!HitWall(p->x,ny+((ny>p->y)?.20f:-.20f)))p->y=ny;if(TriggerDown(n))Shoot(n,now);}
static void UpdateProjectiles(DWORD now,float dt){
 int i;
 for(i=0;i<64;i++)if(g_projectiles[i].active){
  Projectile* q=&g_projectiles[i];Player* target=&g_p[1-q->owner];
  if(q->wildcard==WILD_ECHO&&!q->echoed&&(DWORD)(now-q->born)>220){
   int k;for(k=0;k<64;k++)if(!g_projectiles[k].active){Projectile* echo=&g_projectiles[k];*echo=*q;echo->damage=(q->damage*50)/100;if(echo->damage<1)echo->damage=1;echo->wildcard=WILD_NONE;echo->echoed=1;echo->born=now;echo->life=q->life-(now-q->born);echo->active=1;q->echoed=1;break;}
  }
  float nx=q->x+q->vx*dt,ny=q->y+q->vy*dt;
  if((DWORD)(now-q->born)>q->life){q->active=0;continue;}
  int wallHit=HitWall(nx+q->radius,ny)||HitWall(nx-q->radius,ny)||HitWall(nx,ny+q->radius)||HitWall(nx,ny-q->radius);
  if(wallHit){
   if(q->wildcard==WILD_PIERCE&&!q->pierced){float sp=sqrtf(q->vx*q->vx+q->vy*q->vy);if(sp<.01f)sp=.01f;nx+=q->vx/sp*1.05f;ny+=q->vy/sp*1.05f;q->pierced=1;}
   else if((q->attack==ELEMENT_AIR||q->wildcard==WILD_RICOCHET)&&q->bounces<1){if(HitWall(nx+q->radius,q->y)||HitWall(nx-q->radius,q->y))q->vx=-q->vx;else q->vy=-q->vy;q->bounces++;nx=q->x+q->vx*dt;ny=q->y+q->vy*dt;}
   else{q->active=0;continue;}
  }
  float oldX=q->x,oldY=q->y,segX=nx-oldX,segY=ny-oldY,segLen=segX*segX+segY*segY;
  q->x=nx;q->y=ny;
  if(target->alive){
   float t=0.0f;if(segLen>0.000001f)t=((target->x-oldX)*segX+(target->y-oldY)*segY)/segLen;
   if(t<0)t=0;if(t>1)t=1;
   float closestX=oldX+segX*t,closestY=oldY+segY*t,dx=target->x-closestX,dy=target->y-closestY,rr=q->radius+.22f;
   if(dx*dx+dy*dy<rr*rr){
    int dmg=q->damage;if(target->marked>0)dmg=(dmg*150)/100;
    Damage(target,dmg,now);
    // Each attack family now has its own impact behavior.
    switch(q->attack){
     case ELEMENT_FIRE: target->burn=3;target->burnNext=now+350;break;
     case ELEMENT_WATER: target->slow=180;target->freeze=0;break;
     case ELEMENT_EARTH: {float d=sqrtf(dx*dx+dy*dy);if(d<.001f)d=.001f;float px=target->x+dx/d*.72f,py=target->y+dy/d*.72f;if(!HitWall(px,target->y))target->x=px;if(!HitWall(target->x,py))target->y=py;break;}
     case ELEMENT_AIR: {int k;float d=sqrtf(dx*dx+dy*dy);if(d<.001f)d=.001f;float px=target->x+dx/d*.48f,py=target->y+dy/d*.48f;if(!HitWall(px,target->y))target->x=px;if(!HitWall(target->x,py))target->y=py;for(k=0;k<64;k++)if(g_projectiles[k].active&&g_projectiles[k].owner!=q->owner){float ax=g_projectiles[k].x-q->x,ay=g_projectiles[k].y-q->y;if(ax*ax+ay*ay<1.8f*1.8f){g_projectiles[k].vx=-g_projectiles[k].vx;g_projectiles[k].vy=-g_projectiles[k].vy;}}break;}
     case ELEMENT_LIGHTNING: target->shock=90;target->slow=90;break;
     case ELEMENT_ICE: target->freeze=110;target->slow=110;break;
     case ELEMENT_NATURE: target->root=90;{Player* owner=&g_p[q->owner];owner->hp+=8;if(owner->hp>owner->maxHp)owner->hp=owner->maxHp;}break;
     case ELEMENT_SHADOW: target->marked=150;{Player* owner=&g_p[q->owner];owner->hp+=dmg/3;if(owner->hp>owner->maxHp)owner->hp=owner->maxHp;}break;
    }
    // Element choice remains an independent secondary payload.
    if(q->element==ELEMENT_WATER)target->slow+=45;
    if(q->element==ELEMENT_ICE)target->freeze+=35;
    if(q->element==ELEMENT_EARTH||q->element==ELEMENT_AIR){float d=sqrtf(dx*dx+dy*dy);if(d<.001f)d=.001f;float push=q->element==ELEMENT_EARTH?.24f:.16f;float px=target->x+dx/d*push,py=target->y+dy/d*push;if(!HitWall(px,target->y))target->x=px;if(!HitWall(target->x,py))target->y=py;}
    if(q->element==ELEMENT_NATURE||q->element==ELEMENT_SHADOW){Player* owner=&g_p[q->owner];owner->hp+=q->element==ELEMENT_NATURE?3:dmg/8;if(owner->hp>owner->maxHp)owner->hp=owner->maxHp;}
    if(q->wildcard==WILD_VOLATILE){target->hp-=3;if(target->hp<=0){target->hp=0;target->alive=0;target->draftPending=1;target->craftSlot=0;}}
    q->active=0;
   }
  }
 }
}
static float AimAngle(Player* p,DWORD now){(void)now;return p->angle;}
static void DrawProjectiles2D(float ox,float oy,float cell){int i;for(i=0;i<64;i++)if(g_projectiles[i].active){Projectile* q=&g_projectiles[i];float x=ox+q->x*cell,y=oy+q->y*cell,r=q->radius*cell;DWORD c=ElementColor(q->element);
 if(q->attack==ELEMENT_LIGHTNING){Rect(x-1,y-r*2,2,r*4,c);Rect(x-4,y-1,8,2,c);}
 else if(q->attack==ELEMENT_EARTH){Rect(x-r,y-r,r*2,r*2,c);Rect(x-r*.35f,y-r*.35f,r*.7f,r*.7f,0xffe0c39a);}
 else if(q->attack==ELEMENT_AIR){Rect(x-r*1.6f,y-r*.4f,r*3.2f,r*.8f,c);}
 else if(q->attack==ELEMENT_NATURE){Rect(x-r*.35f,y-r*1.6f,r*.7f,r*3.2f,c);Rect(x-r*1.2f,y-r*.7f,r*2.4f,r*.6f,c);}
 else if(q->attack==ELEMENT_ICE){Rect(x-r*.7f,y-r*1.4f,r*1.4f,r*2.8f,c);Rect(x-r*1.4f,y-r*.7f,r*2.8f,r*1.4f,c);}
 else if(q->attack==ELEMENT_SHADOW){Rect(x-r*1.25f,y-r*1.25f,r*2.5f,r*2.5f,0xff604078);Rect(x-r*.65f,y-r*.65f,r*1.3f,r*1.3f,c);}
 else if(q->attack==ELEMENT_WATER){Rect(x-r*.45f,y-r*1.1f,r*.9f,r*2.2f,c);Rect(x-r*.9f,y-r*.35f,r*1.8f,r*.7f,c);}
 else{Rect(x-r,y-r,r*2,r*2,c);Rect(x-r*.4f,y-r*.4f,r*.8f,r*.8f,0xffffd47a);}
}}
static void Draw2D(Player* p,int enemyIndex,float offset,float w,float h) {
 int x,y; float cell=((w<h-75.0f)?w:(h-75.0f))/MAP_H;
 float ox=offset+(w-MAP_W*cell)*0.5f,oy=38.0f;
 Rect(offset,0,w,h,0xff101923);
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++) {
  DWORD c=IsWall(x,y)?0xff596777:0xff202e39;
  Rect(ox+x*cell,oy+y*cell,cell-1,cell-1,c);
 }
 DrawProjectiles2D(ox,oy,cell);
 Player* e=&g_p[enemyIndex];
 if(e->alive && CanSee(p,e)) {
  Rect(ox+e->x*cell-cell*0.18f,oy+e->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xffff5555);
 }
 Rect(ox+p->x*cell-cell*0.18f,oy+p->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xff55dfff);
 // Aim line stops at the first wall or the opposing player.
 {
  Player* enemy=&g_p[enemyIndex];
  float aim=AimAngle(p,GetTickCount());
  float dx=cosf(aim),dy=sinf(aim);
  float wallDist=RayDistance(p->x,p->y,aim,NULL);
  float endDist=wallDist;
  float ex=enemy->x-p->x,ey=enemy->y-p->y;
  float along=ex*dx+ey*dy;
  float across=fabsf(ex*dy-ey*dx);
  if(enemy->alive && along>0.0f && along<endDist && across<0.22f)endDist=along;
  for(float d=0.10f;d<endDist;d+=0.10f) {
   float fx=p->x+dx*d,fy=p->y+dy*d;
   Rect(ox+fx*cell-1.5f,oy+fy*cell-1.5f,3,3,0xffffffff);
  }
 }
}
static void AddTexturedQuad4(float x0,float y0,float x1,float y1,float u00,float v00,float u10,float v10,float u01,float v01,float u11,float v11,DWORD color) {
 if(g_texVertCount+6>TEX_BATCH_CAPACITY)FlushTextureBatch(g_batchTexture);
 if(!g_batchTexture)return;
 float r=((color>>16)&255)/255.0f,g=((color>>8)&255)/255.0f,b=(color&255)/255.0f;
 Vtx a={x0,y0,0,1,r,g,b,1,u00,v00};
 Vtx c={x1,y0,0,1,r,g,b,1,u10,v10};
 Vtx d={x0,y1,0,1,r,g,b,1,u01,v01};
 Vtx e={x1,y1,0,1,r,g,b,1,u11,v11};
 g_texVerts[g_texVertCount++]=a;g_texVerts[g_texVertCount++]=c;g_texVerts[g_texVertCount++]=d;
 g_texVerts[g_texVertCount++]=d;g_texVerts[g_texVertCount++]=c;g_texVerts[g_texVertCount++]=e;
}
static void AddTexturedQuad(float x0,float y0,float x1,float y1,float u0,float v0,float u1,float v1,DWORD color) {
 AddTexturedQuad4(x0,y0,x1,y1,u0,v0,u1,v0,u0,v1,u1,v1,color);
}
static void FlushTextureBatch(IDirect3DTexture9* texture) {
 if(g_texVertCount<=0)return;
 g_dev->SetPixelShader(g_texturePixelShader);
 g_dev->SetTexture(0,texture);
 g_dev->SetSamplerState(0,D3DSAMP_ADDRESSU,(texture==g_avatarTexture[0]||texture==g_avatarTexture[1])?D3DTADDRESS_CLAMP:D3DTADDRESS_WRAP);
 g_dev->SetSamplerState(0,D3DSAMP_ADDRESSV,(texture==g_avatarTexture[0]||texture==g_avatarTexture[1])?D3DTADDRESS_CLAMP:D3DTADDRESS_WRAP);
 g_dev->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
 g_dev->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
 g_dev->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR);
 g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST,(UINT)(g_texVertCount/3),g_texVerts,sizeof(Vtx));
 g_dev->SetTexture(0,NULL);
 g_dev->SetPixelShader(g_pixelShader);
 g_texVertCount=0;
}
static void Mode7UV(Player* p,float sx,float sy,float offset,float w,float h,float horizon,float* u,float* v) {
 float camera=((sx-offset)/w-0.5f)*1.12f;
 float ray=p->angle+atanf(camera);
 float dy=fabsf(sy-horizon);
 if(dy<1.0f)dy=1.0f;
 // Bound the horizon singularity so the first rows cannot smear across
 // hundreds of world units. World-space UVs wrap in the texture sampler.
 float distance=(0.5f*(h*0.72f))/dy;
 if(distance>16.0f)distance=16.0f;
 if(distance<0.35f)distance=0.35f;
 float wx=p->x+cosf(ray)*distance;
 float wy=p->y+sinf(ray)*distance;
 *u=wx;*v=wy;
}
static void DrawMode7Ceiling(Player* p,float offset,float w,float h,float horizon) {
 const float tileW=32.0f,tileH=8.0f;
 int x,y;
 if(!g_floorTexture || !g_texturePixelShader || w<=0.0f || horizon<=0.0f)return;
 FlushColorBatch();
 g_batchTexture=g_floorTexture;g_texVertCount=0;
 for(y=0;y<horizon;y+=(int)tileH) {
  float y1=(float)y+tileH;if(y1>horizon)y1=horizon;
  for(x=0;x<(int)w;x+=(int)tileW) {
   float x1=(float)x+tileW;if(x1>w)x1=w;
   float u00,v00,u10,v10,u01,v01,u11,v11;
   Mode7UV(p,offset+(float)x,(float)y,offset,w,h,horizon,&u00,&v00);
   Mode7UV(p,offset+x1,(float)y,offset,w,h,horizon,&u10,&v10);
   Mode7UV(p,offset+(float)x,y1,offset,w,h,horizon,&u01,&v01);
   Mode7UV(p,offset+x1,y1,offset,w,h,horizon,&u11,&v11);
   AddTexturedQuad4(offset+x,(float)y,offset+x1,y1,u00,v00,u10,v10,u01,v01,u11,v11,0xffffffff);
  }
 }
 FlushTextureBatch(g_floorTexture);
}
static void DrawMode7Floor(Player* p,float offset,float w,float h,float horizon) {
 const float tileW=32.0f,tileH=8.0f;
 int x,y;
 if(!g_floorTexture || !g_texturePixelShader || w<=0.0f || horizon>=h)return;
 FlushColorBatch();
 g_batchTexture=g_floorTexture;g_texVertCount=0;
 for(y=(int)horizon;y<(int)h;y+=(int)tileH) {
  float y0=(float)y;if(y0<horizon)y0=horizon;
  float y1=y0+tileH;if(y1>h)y1=h;
  for(x=0;x<(int)w;x+=(int)tileW) {
   float x0=(float)x,x1=x0+tileW;if(x1>w)x1=w;
   float u00,v00,u10,v10,u01,v01,u11,v11;
   Mode7UV(p,offset+x0,y0,offset,w,h,horizon,&u00,&v00);
   Mode7UV(p,offset+x1,y0,offset,w,h,horizon,&u10,&v10);
   Mode7UV(p,offset+x0,y1,offset,w,h,horizon,&u01,&v01);
   Mode7UV(p,offset+x1,y1,offset,w,h,horizon,&u11,&v11);
   AddTexturedQuad4(offset+x0,y0,offset+x1,y1,u00,v00,u10,v10,u01,v01,u11,v11,0xffffffff);
  }
 }
 FlushTextureBatch(g_floorTexture);
}
static void DrawMode7FloorCeiling(Player* p,float offset,float w,float h,float horizon) {
 int x,y;
 const float xs=8.0f,ys=4.0f;
 g_texVertCount=0;
 g_batchTexture=g_floorTexture;
 for(y=0;y+ys<horizon;y+=(int)ys) {
  for(x=0;x<(int)w;x+=(int)xs) {
   float u00,v00,u10,v10,u01,v01,u11,v11;
   float x1=(float)x+xs;if(x1>w)x1=w;
   Mode7UV(p,offset+x,(float)y,offset,w,h,horizon,&u00,&v00);
   Mode7UV(p,offset+x1,(float)y,offset,w,h,horizon,&u10,&v10);
   Mode7UV(p,offset+x,(float)y+ys,offset,w,h,horizon,&u01,&v01);
   Mode7UV(p,offset+x1,(float)y+ys,offset,w,h,horizon,&u11,&v11);
   AddTexturedQuad4(offset+x,(float)y,offset+x1,(float)y+ys,u00,v00,u10,v10,u01,v01,u11,v11,0xffffffff);
  }
 }
 y=((int)(horizon/ys)+1)*(int)ys;
 for(;y+ys<=h;y+=(int)ys) {
  for(x=0;x<(int)w;x+=(int)xs) {
   float u00,v00,u10,v10,u01,v01,u11,v11;
   float x1=(float)x+xs;if(x1>w)x1=w;
   Mode7UV(p,offset+x,(float)y,offset,w,h,horizon,&u00,&v00);
   Mode7UV(p,offset+x1,(float)y,offset,w,h,horizon,&u10,&v10);
   Mode7UV(p,offset+x,(float)y+ys,offset,w,h,horizon,&u01,&v01);
   Mode7UV(p,offset+x1,(float)y+ys,offset,w,h,horizon,&u11,&v11);
   AddTexturedQuad4(offset+x,(float)y,offset+x1,(float)y+ys,u00,v00,u10,v10,u01,v01,u11,v11,0xffffffff);
  }
 }
 FlushTextureBatch(g_floorTexture);
}
static void DrawTexturedWalls(Player* p,float offset,float w,float h,float horizon) {
 int col,side;
 FlushColorBatch();
 g_texVertCount=0;
 g_batchTexture=g_wallTexture;
 for(col=0;col<(int)w;col+=4) {
  float camera=((float)col/w-0.5f)*1.12f;
  float ray=p->angle+atanf(camera);
  float d=RayDistance(p->x,p->y,ray,&side);
  float corrected=d*cosf(ray-p->angle);
  if(corrected<0.05f)corrected=0.05f;
  float wallH=(h*0.72f)/corrected;
  if(wallH>h*1.5f)wallH=h*1.5f;
  float top=horizon-wallH*0.5f,bottom=top+wallH;
  float clipTop=top<0?0:top,clipBottom=bottom>h?h:bottom;
  if(clipBottom<=clipTop)continue;
  float hit=side==0?p->y+d*sinf(ray):p->x+d*cosf(ray);
  hit-=floorf(hit);
  if((side==0&&cosf(ray)>0)||(side==1&&sinf(ray)<0))hit=1.0f-hit;
  float vt=(clipTop-top)/wallH,vb=(clipBottom-top)/wallH;
  DWORD shade=Shade(0xffffffff,1.0f/(1.0f+corrected*0.12f));
  AddTexturedQuad(offset+(float)col,clipTop,offset+(float)col+4.2f,clipBottom,hit,vt,hit,vb,shade);
 }
 FlushTextureBatch(g_wallTexture);
}
static void UpdateAvatarRenderers(float dt) {
 int i;
 if(!g_avatarSystemInitialized) {
  if(!PlayersSignedIn())return;
  HRESULT hr=XAvatarInitialize(XAVATAR_COORDINATE_SYSTEM_RIGHT_HANDED,
                               XAVATAR_INITIALIZE_FLAGS_ENABLERENDERER,5,2,g_dev);
  if(FAILED(hr)) { OutputDebugStringA("SplitFire360: XAvatarInitialize failed; system avatars unavailable\n"); return; }
  g_avatarSystemInitialized=1;
  OutputDebugStringA("SplitFire360: Xbox 360 avatar system initialized\n");
 }
 for(i=0;i<2;i++) {
  if(!g_avatarRenderer[i]) {
   HRESULT hr=XAvatarGetMetadataLocalUser((DWORD)i,&g_avatarMetadata[i],NULL);
   if(hr==ERROR_SUCCESS) {
    hr=XAvatarCreateRenderer(&g_avatarMetadata[i],XAVATAR_COMPONENT_MASK_ALL,
                             XAVATAR_SHADOW_SIZE_NONE,
                             XAVATAR_MIPMAP_RECOMMENDED_BUFFER_SIZE,0,
                             &g_avatarRenderer[i]);
    if(FAILED(hr)) { g_avatarRenderer[i]=NULL; OutputDebugStringA("SplitFire360: XAvatarCreateRenderer failed\n"); }
    else {
     g_avatarRenderer[i]->SetLevelOfDetail(XAVATAR_RENDER_LOD_LOW);
     OutputDebugStringA(i==0?"SplitFire360: P1 Xbox avatar loading\n":"SplitFire360: P2 Xbox avatar loading\n");
    }
   } else OutputDebugStringA(i==0?"SplitFire360: P1 avatar metadata unavailable\n":"SplitFire360: P2 avatar metadata unavailable\n");
  }
  if(g_avatarRenderer[i]) {
   HRESULT updateHr=g_avatarRenderer[i]->Update(dt*1000.0f);
   if(FAILED(updateHr))OutputDebugStringA(i==0?"SplitFire360: P1 avatar update failed\\n":"SplitFire360: P2 avatar update failed\\n");
  }
 }
}
static void RenderAvatarTextures(void) {
 if(!g_avatarRenderSurface||!g_avatarDepthSurface||!g_avatarTexture[0]||!g_avatarTexture[1])return;
 IDirect3DSurface9* originalTarget=NULL;
 IDirect3DSurface9* originalDepth=NULL;
 HRESULT targetHr=g_dev->GetRenderTarget(0,&originalTarget);
 if(FAILED(targetHr)||!originalTarget)return;
 g_dev->GetDepthStencilSurface(&originalDepth);
 D3DVIEWPORT9 oldViewport;
 ZeroMemory(&oldViewport,sizeof(oldViewport));
 g_dev->GetViewport(&oldViewport);
 const D3DRECT tiles[2]={{0,0,512,256},{0,256,512,512}};
 const D3DVECTOR4 clearColor={0.0f,0.0f,0.0f,0.0f};
 XMVECTOR eye=XMVectorSet(0.0f,0.75f,1.1f,0.0f);
 XMVECTOR look=XMVectorSet(0.0f,0.0f,-1.0f,0.0f);
 XMVECTOR up=XMVectorSet(0.0f,1.0f,0.0f,0.0f);
 XMMATRIX view=XMMatrixLookToRH(eye,look,up);
 XMMATRIX projection=XMMatrixPerspectiveFovRH(PI/4.0f,1.0f,0.01f,20.0f);
 D3DVIEWPORT9 avatarViewport;
 avatarViewport.X=0;avatarViewport.Y=0;avatarViewport.Width=512;avatarViewport.Height=256;
 avatarViewport.MinZ=0.0f;avatarViewport.MaxZ=1.0f;
 for(int i=0;i<2;i++) {
  if(!g_avatarRenderer[i])continue;
  HRESULT status=g_avatarRenderer[i]->GetStatus();
  if(status!=S_OK) {
   if(status!=E_PENDING)OutputDebugStringA(i==0?"SplitFire360: P1 avatar renderer status is an error\\n":"SplitFire360: P2 avatar renderer status is an error\\n");
   g_avatarTextureReady[i]=0;
   continue;
  }
  Player* viewer=&g_p[1-i];
  Player* target=&g_p[i];
  float towardViewer=atan2f(viewer->y-target->y,viewer->x-target->x);
  float yaw=NormAngle(target->angle-towardViewer);
  XMMATRIX scale=XMMatrixScaling(1.0f,1.0f,1.0f);
  XMMATRIX rotation=XMMatrixRotationY(yaw);
  XMMATRIX translation=XMMatrixTranslation(0.0f,0.0f,-2.85f);
  XMMATRIX world=XMMatrixMultiply(XMMatrixMultiply(rotation,scale),translation);
  if(FAILED(g_dev->SetRenderTarget(0,g_avatarRenderSurface)))continue;
  g_dev->SetDepthStencilSurface(g_avatarDepthSurface);
  g_dev->SetViewport(&avatarViewport);
  g_dev->SetRenderState(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_ALL);
  HRESULT tileHr=g_dev->BeginTiling(0,2,tiles,&clearColor,1,0);
  if(SUCCEEDED(tileHr)) {
   HRESULT renderHr=g_avatarRenderer[i]->Render(g_dev,world,view,projection);
   if(FAILED(renderHr))OutputDebugStringA(i==0?"SplitFire360: P1 avatar render failed\\n":"SplitFire360: P2 avatar render failed\\n");
   HRESULT resolveHr=g_dev->EndTiling(0,NULL,g_avatarTexture[i],NULL,1,0,NULL);
   if(SUCCEEDED(renderHr)&&SUCCEEDED(resolveHr))g_avatarTextureReady[i]=1;
   else g_avatarTextureReady[i]=0;
  } else OutputDebugStringA("SplitFire360: avatar BeginTiling failed\\n");
  g_dev->SetRenderTarget(0,originalTarget);
  g_dev->SetDepthStencilSurface(originalDepth);
  g_dev->SetViewport(&oldViewport);
 }
 if(originalDepth)originalDepth->Release();
 originalTarget->Release();
}
static void DrawAvatarModel(Player* viewer,Player* target,int targetIndex,float offset,float w,float h,float horizon) {
 float dx=target->x-viewer->x,dy=target->y-viewer->y;
 float distance=sqrtf(dx*dx+dy*dy),angle=atan2f(dy,dx);
 float relative=NormAngle(angle-viewer->angle);
 if(distance<0.18f||fabsf(relative)>=0.72f)return;
 if(distance>=RayDistance(viewer->x,viewer->y,angle,NULL))return;

 // Draw the native Xbox Avatar Renderer output. The avatar is rendered once
 // per frame into its own transparent 512x512 texture by RenderAvatarTextures.
 if(g_avatarTextureReady[targetIndex]&&g_avatarTexture[targetIndex]) {
  float screenX=offset+w*0.5f+(relative/1.12f)*w;
  float spriteH=(h*0.72f*1.35f)/distance;
  float spriteW=spriteH*0.62f;
  if(spriteH>h*0.9f){spriteH=h*0.9f;spriteW=spriteH*0.62f;}
  float top=horizon-spriteH*0.52f;
  float bottom=horizon+spriteH*0.48f;
  if(spriteW<5.0f||bottom<0.0f||top>h)return;
  FlushColorBatch();
  FlushTextureBatch(g_batchTexture);
  g_batchTexture=g_avatarTexture[targetIndex];
  g_dev->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
  g_dev->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
  g_dev->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
  AddTexturedQuad(screenX-spriteW*0.5f,top,screenX+spriteW*0.5f,bottom,0.0f,0.0f,1.0f,1.0f,0xffffffff);
  FlushTextureBatch(g_avatarTexture[targetIndex]);
  g_dev->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
  g_dev->SetTexture(0,NULL);
  g_dev->SetPixelShader(g_pixelShader);
  return;
 }
 // Keep a visible fallback until the local avatar has finished loading.
 float screenX=offset+w*0.5f+(relative/1.12f)*w;
 float spriteH=(h*0.72f*1.35f)/distance;
 float spriteW=spriteH*0.48f;
 float top=horizon-spriteH*0.52f;
 float bottom=horizon+spriteH*0.48f;
 if(spriteH>h*0.9f){spriteH=h*0.9f;top=horizon-spriteH*0.52f;bottom=horizon+spriteH*0.48f;spriteW=spriteH*0.48f;}
 if(spriteW<5.0f||bottom<0.0f||top>h)return;

 DWORD body=targetIndex==0?0xff4e9fca:0xffd58a45;
 DWORD shade=targetIndex==0?0xff286080:0xff8c542b;
 DWORD trim=0xffe7edf2;
 float head=spriteW*0.34f;
 // Legs and boots.
 Rect(screenX-spriteW*0.34f,bottom-spriteH*0.30f,spriteW*0.25f,spriteH*0.27f,shade);
 Rect(screenX+spriteW*0.09f,bottom-spriteH*0.30f,spriteW*0.25f,spriteH*0.27f,shade);
 Rect(screenX-spriteW*0.39f,bottom-spriteH*0.07f,spriteW*0.32f,spriteH*0.07f,0xff18232d);
 Rect(screenX+spriteW*0.07f,bottom-spriteH*0.07f,spriteW*0.32f,spriteH*0.07f,0xff18232d);
 // Torso and arms.
 Rect(screenX-spriteW*0.30f,horizon-spriteH*0.18f,spriteW*0.60f,spriteH*0.43f,body);
 Rect(screenX-spriteW*0.49f,horizon-spriteH*0.16f,spriteW*0.20f,spriteH*0.39f,shade);
 Rect(screenX+spriteW*0.29f,horizon-spriteH*0.16f,spriteW*0.20f,spriteH*0.39f,shade);
 // Head, neck, and a small directional faceplate.
 Rect(screenX-head*0.5f,horizon-spriteH*0.48f,head,head,0xffc99f7b);
 Rect(screenX-head*0.58f,horizon-spriteH*0.50f,head*1.16f,head*0.27f,shade);
 Rect(screenX-head*0.30f,horizon-spriteH*0.34f,head*0.60f,head*0.13f,trim);
 Rect(screenX-spriteW*0.10f,horizon-spriteH*0.22f,spriteW*0.20f,spriteH*0.06f,trim);
}
static void DrawRaycast(Player* p,int enemyIndex,float offset,float w,float h) {
 int col;
 float horizon=h*0.49f;
 Rect(offset,0,w,h,0xff263b55);
 Rect(offset,horizon,w,h-horizon,0xff30302c);
 // Render the ceiling first so the wall columns naturally cover its lower edge.
 if(g_floorTexture && g_texturePixelShader) {
  DrawMode7Ceiling(p,offset,w,h,horizon);
  DrawMode7Floor(p,offset,w,h,horizon);
 }
 // Textured walls remain the primary raycast pass; solid walls are the fallback.
 if(g_wallTexture && g_texturePixelShader) {
  DrawTexturedWalls(p,offset,w,h,horizon);
 } else {
  for(col=0;col<(int)w;col+=4) {
   int side;float camera=((float)col/w-0.5f)*1.12f,ray=p->angle+atanf(camera);
   float d=RayDistance(p->x,p->y,ray,&side),corrected=d*cosf(ray-p->angle);
   if(corrected<0.05f)corrected=0.05f;
   float wallH=(h*0.72f)/corrected;if(wallH>h*1.5f)wallH=h*1.5f;
   DWORD c=Shade(side?0xff65717c:0xff9aa8b5,1.0f/(1.0f+corrected*0.12f));
   Rect(offset+(float)col,horizon-wallH*0.5f,4.2f,wallH,c);
  }
 }
 Player* e=&g_p[enemyIndex];
 for(int m=0;m<64;m++)if(g_projectiles[m].active){Projectile* q=&g_projectiles[m];float dx=q->x-p->x,dy=q->y-p->y,d=sqrtf(dx*dx+dy*dy),a=NormAngle(atan2f(dy,dx)-p->angle);
  if(d>.10f&&fabsf(a)<.72f&&d<RayDistance(p->x,p->y,atan2f(dy,dx),NULL)){float sx=offset+w*.5f+(a/1.12f)*w,size=(h*.15f)/d;if(size<4)size=4;if(size>h*.12f)size=h*.12f;DWORD c=ElementColor(q->element);
   if(q->attack==ELEMENT_FIRE){Rect(sx-size*.38f,horizon-size*.75f,size*.76f,size*1.5f,0xffe34b20);Rect(sx-size*.18f,horizon-size*.95f,size*.36f,size*.65f,0xffffd45c);}
   else if(q->attack==ELEMENT_WATER){Rect(sx-size*.22f,horizon-size*.7f,size*.44f,size*1.4f,0xffa8edff);Rect(sx-size*.52f,horizon-size*.2f,size*1.04f,size*.4f,c);}
   else if(q->attack==ELEMENT_EARTH){Rect(sx-size*.55f,horizon-size*.55f,size*1.1f,size*1.1f,0xff795b3d);Rect(sx-size*.28f,horizon-size*.28f,size*.56f,size*.56f,0xffd0b18a);}
   else if(q->attack==ELEMENT_LIGHTNING){Rect(sx-1,horizon-size*1.8f,2,size*3.6f,c);Rect(sx-size*.35f,horizon-1,size*.7f,2,c);}
   else if(q->attack==ELEMENT_AIR){Rect(sx-size*.9f,horizon-size*.22f,size*1.8f,size*.44f,c);Rect(sx-size*.4f,horizon-size*.48f,size*.8f,size*.96f,0xffe8f8ff);}
   else if(q->attack==ELEMENT_NATURE){Rect(sx-size*.2f,horizon-size,size*.4f,size*2,c);Rect(sx-size*.7f,horizon-size*.3f,size*1.4f,size*.3f,c);}
   else if(q->attack==ELEMENT_ICE){Rect(sx-size*.35f,horizon-size,size*.7f,size*2,c);Rect(sx-size*.7f,horizon-size*.35f,size*1.4f,size*.7f,c);}
   else if(q->attack==ELEMENT_SHADOW){Rect(sx-size*.6f,horizon-size*.6f,size*1.2f,size*1.2f,0xff24152f);Rect(sx-size*.3f,horizon-size*.3f,size*.6f,size*.6f,c);}
  }}
 DrawAvatarModel(p,e,enemyIndex,offset,w,h,horizon);
 float crossX=offset+w*0.5f+NormAngle(AimAngle(p,GetTickCount())-p->angle)*w/1.12f;
 Rect(crossX-9,horizon-1,18,2,0xffffffff);
 Rect(crossX-1,horizon-9,2,18,0xffffffff);
 Rect(offset+w*0.5f-28,h-66,56,44,0xff111820);
 Rect(offset+w*0.5f-8,h-84,16,24,0xff202b36);
}

static const BYTE g_font[36][5] = {
 {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
 {7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
 {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
 {6,5,6,4,4},{2,5,5,3,1},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
 {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},
 {7,5,5,5,7},{2,6,2,2,7},{6,1,2,4,7},{6,1,2,1,6},{5,5,7,1,1},
 {7,4,6,1,6},{3,4,6,5,2},{7,1,2,2,2},{2,5,2,5,2},{6,5,6,1,6}
};
static void DrawString(const char* text,float x,float y,float scale,DWORD color) {
 int i,r,c;
 for(i=0;text[i];i++) {
  char ch=text[i];
  int index=-1;
  if(ch>='A'&&ch<='Z')index=ch-'A';
  else if(ch>='0'&&ch<='9')index=26+ch-'0';
  if(index>=0) {
   for(r=0;r<5;r++)for(c=0;c<3;c++)
    if(g_font[index][r]&(1<<(2-c)))Rect(x+(i*4+c)*scale,y+r*scale,scale,scale,color);
  }
 }
}

static void DrawDraftPanel(Player* p,float offset,float w){int slot=p->craftSlot;DWORD accent=p==&g_p[0]?0xff38bde8:0xffef9a45;Rect(offset+16,82,w-32,548,0xee101923);DrawString("CRAFT YOUR PROJECTILE",offset+30,96,2.8f,0xffffffff);const char* vals[3]={g_attackNames[p->attackType],g_elementNames[p->elementType],g_wildNames[p->wildcardType]};const char* desc[3]={g_attackDesc[p->attackType],g_elementDesc[p->elementType],g_wildDesc[p->wildcardType]};const char* labels[3]={"ATTACK TYPE","ELEMENT TYPE","WILDCARD"};int i;for(i=0;i<3;i++){float y=150+i*130;Rect(offset+24,y,w-48,108,i==slot?accent:0xff344452);DrawString(labels[i],offset+38,y+10,2.3f,0xffdce8f0);DrawString(vals[i],offset+38,y+37,3,ElementColor(i==0?p->attackType:(i==1?p->elementType:4)));DrawString(desc[i],offset+38,y+76,1.35f,0xffe1e9ef);}DrawString("DPAD LEFT RIGHT SLOT UP DOWN CHANGE",offset+28,548,1.7f,0xffe1e9ef);DrawString("A CRAFT AND RESPAWN",offset+28,580,2,0xffffffff);DrawString("WILDCARDS ALWAYS ADD A DRAWBACK",offset+28,608,1.7f,0xffffc47a);}
static void DrawHealth(Player* p,float offset,float w){Rect(offset+14,12,w-28,10,0xff343c45);float r=p->hp/(float)(p->maxHp>0?p->maxHp:100);if(r>1)r=1;Rect(offset+14,12,(w-28)*r,10,p->hp>35?0xff38c878:0xffe34c4c);Rect(offset+14,27,(w-28)*(p->ammo/5.0f),5,0xffe5c15c);DrawString(CraftName(p),offset+14,42,1.8f,ElementColor(p->elementType));char a[12];sprintf(a,"%d",p->ammo);DrawString(a,offset+14,57,2,0xffe5c15c);}
static void DrawMenuPanel(int n,float offset,float w,float h){Player* p=&g_p[n];DWORD ac=n==0?0xff38bde8:0xffef9a45;Rect(offset,0,w,h,0xff101923);Rect(offset+30,35,w-60,h-70,0xff1d2a36);Rect(offset+30,35,w-60,8,ac);DrawString(n==0?"PLAYER 1":"PLAYER 2",offset+65,65,5,0xffffffff);DrawString("STARTER CRAFT",offset+65,105,3,0xffd5e0e8);Rect(offset+60,170,w-120,100,ac);DrawString("FIREBALL",offset+90,195,5,0xffffffff);DrawString("FIRE ELEMENT  NO WILDCARD",offset+90,235,2.2f,0xffffffff);Rect(offset+60,405,(w-140)*.5f,48,p->mode==0?ac:0xff344452);DrawString("RAYCAST",offset+80,421,3,0xffffffff);Rect(offset+80+(w-140)*.5f,405,(w-140)*.5f,48,p->mode==1?ac:0xff344452);DrawString("2D",offset+100+(w-140)*.5f,421,4,0xffffffff);Rect(offset+60,500,w-120,18,p->ready?0xff39c978:0xff5b6670);DrawString(p->ready?"READY":"PRESS A TO READY",offset+65,540,3,0xffffffff);DrawString("Y SWITCH VIEW",offset+65,575,2,0xffaab8c5);DrawString("DEATH OPENS THE CRAFTING BENCH",offset+65,595,1.7f,0xffaab8c5);DrawString("LS MOVE RS TURN RT FIRE B RELOAD",offset+65,625,1.7f,0xffaab8c5);}
static void DrawPlayerView(int n,float x,float w) {
 Player* p=&g_p[n];
 if(g_state==STATE_WEAPON_SELECT) { DrawMenuPanel(n,x,w,(float)SCREEN_H); return; }
 if(p->mode==0)DrawRaycast(p,1-n,x,w,(float)SCREEN_H);
 else Draw2D(p,1-n,x,w,(float)SCREEN_H);
 DrawHealth(p,x,w);
 if(!p->alive && p->draftPending)DrawDraftPanel(p,x,w);
 else if(!p->alive)Rect(x+w*0.25f,SCREEN_H*0.43f,w*0.5f,40,0xff9d2424);
}
static void DrawMainMenu() {
 int i;
 Rect(0,0,SCREEN_W,SCREEN_H,0xff101923);
 Rect(90,65,SCREEN_W-180,590,0xff1d2a36);
 Rect(90,65,SCREEN_W-180,9,0xff38bde8);
 DrawString("SPLITFIRE 360",155,115,9.0f,0xffffffff);
 DrawString("TWO PLAYER ARENA SHOOTER",160,220,4.0f,0xff9fb5c7);
 for(i=0;i<3;i++)Rect(170,310+i*82,SCREEN_W-340,58,i==g_menuChoice?0xff287b9c:0xff344452);
 DrawString("PLAY",210,329,5.0f,0xffffffff);
 DrawString("SELECT MAP",210,411,5.0f,0xffffffff);
 DrawString("MAP EDITOR",210,493,5.0f,0xffffffff);
 DrawString(XUserGetSigninState(0)==eXUserSigninState_NotSignedIn?"P1 SIGN IN REQUIRED":"P1 SIGNED IN",170,558,2.6f,XUserGetSigninState(0)==eXUserSigninState_NotSignedIn?0xffffb36b:0xff55d68b);
 DrawString(XUserGetSigninState(1)==eXUserSigninState_NotSignedIn?"P2 SIGN IN REQUIRED":"P2 SIGNED IN",610,558,2.6f,XUserGetSigninState(1)==eXUserSigninState_NotSignedIn?0xffffb36b:0xff55d68b);
 DrawString("BOTH PLAYERS MUST SIGN IN TO PLAY",170,602,2.6f,0xffaab8c5);
}
static void DrawMapSelect() {
 int i;
 const char* labels[5]={"ARENA ONE","CROSSROADS","PILLARS","CUSTOM MAP","EDIT CUSTOM"};
 Rect(0,0,SCREEN_W,SCREEN_H,0xff101923);
 DrawString("SELECT ARENA",140,55,7.0f,0xffffffff);
 for(i=0;i<5;i++) {
  Rect(150,135+i*88,SCREEN_W-300,62,i==g_mapChoice?0xff287b9c:0xff344452);
  DrawString(labels[i],190,155+i*88,4.0f,0xffffffff);
 }
 DrawString("A SELECT B BACK",155,620,3.0f,0xffaab8c5);
}
static void DrawMapEditor() {
 int x,y;
 float cell=28.0f, ox=414.0f, oy=125.0f;
 Rect(0,0,SCREEN_W,SCREEN_H,0xff101923);
 DrawString("MAP EDITOR",95,65,7.0f,0xffffffff);
 DrawString("P1 DRAW WALLS WITH A",95,155,3.0f,0xffd7e2ec);
 DrawString("X ERASE WALL",95,205,3.0f,0xffd7e2ec);
 DrawString("DPAD MOVE CURSOR",95,255,3.0f,0xffd7e2ec);
 DrawString("B SAVE AND RETURN",95,305,3.0f,0xffd7e2ec);
 DrawString("SPAWN TILES LOCKED",95,350,3.0f,0xffd7e2ec);
 DrawString("CUSTOM MAP",95,390,4.0f,0xff38bde8);
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++) {
  DWORD c=g_map[y][x]=='#'?0xff657687:0xff263541;
  Rect(ox+x*cell,oy+y*cell,cell-2,cell-2,c);
 }
 Rect(ox+g_editorX*cell+3,oy+g_editorY*cell+3,cell-8,cell-8,0xffffd34d);
}
static void UpdateGame() {
 DWORD now=GetTickCount();
 float dt=(g_lastTick==0)?0.016f:(now-g_lastTick)/1000.0f;
 g_lastTick=now; if(dt>0.05f)dt=0.05f;
 ReadPads();
  UpdateAvatarRenderers(dt);
 if(g_state==STATE_MAIN_MENU) {
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_UP))g_menuChoice=(g_menuChoice+2)%3;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_DOWN))g_menuChoice=(g_menuChoice+1)%3;
  if(PressA(0)) {
   if(g_menuChoice==0) { if(PlayersSignedIn()){g_state=STATE_WEAPON_SELECT;g_p[0].ready=g_p[1].ready=0;} }
   else if(g_menuChoice==1) { g_state=STATE_MAP_SELECT; g_mapChoice=0; }
   else { ResetCustomMap(); g_editorX=1; g_editorY=1; g_state=STATE_MAP_EDITOR; }
  }
 } else if(g_state==STATE_MAP_SELECT) {
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_UP))g_mapChoice=(g_mapChoice+4)%5;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_DOWN))g_mapChoice=(g_mapChoice+1)%5;
  if(PressB(0))g_state=STATE_MAIN_MENU;
  if(PressA(0)) {
   if(g_mapChoice<3) { if(PlayersSignedIn()){LoadMap(g_mapChoice);g_state=STATE_WEAPON_SELECT;g_p[0].ready=g_p[1].ready=0;} }
   else if(g_mapChoice==3) { if(PlayersSignedIn()){LoadCustomMap();g_state=STATE_WEAPON_SELECT;g_p[0].ready=g_p[1].ready=0;} }
   else { LoadCustomMap(); g_editorX=1; g_editorY=1; g_state=STATE_MAP_EDITOR; }
  }
 } else if(g_state==STATE_MAP_EDITOR) {
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_LEFT) && g_editorX>1)g_editorX--;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_RIGHT) && g_editorX<MAP_W-2)g_editorX++;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_UP) && g_editorY>1)g_editorY--;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_DOWN) && g_editorY<MAP_H-2)g_editorY++;
  if(PressA(0) && !((g_editorX==1 && g_editorY==1) || (g_editorX==14 && g_editorY==14)))g_map[g_editorY][g_editorX]='#';
  if(PressX(0))g_map[g_editorY][g_editorX]='.';
  if(PressB(0)) { SaveCustomMap(); g_state=STATE_MAP_SELECT; g_mapChoice=3; }
 } else if(g_state==STATE_WEAPON_SELECT) {
  UpdatePlayer(0,now,dt); UpdatePlayer(1,now,dt);
  if(g_p[0].ready && g_p[1].ready) {
   OutputDebugStringA("SplitFire360: both players ready; initializing match\\n");
   StartNewRun();
   g_state=STATE_MATCH;
   OutputDebugStringA("SplitFire360: match state entered\\n");
  }
 } else if(g_state==STATE_MATCH) {
  if(Pressed(0,XINPUT_GAMEPAD_BACK)) { g_state=STATE_MAIN_MENU; g_p[0].ready=g_p[1].ready=0; }
  else { UpdatePlayer(0,now,dt); UpdatePlayer(1,now,dt); UpdateProjectiles(now,dt); }
 }
}
static void Render() {
 g_dev->Clear(0,NULL,D3DCLEAR_TARGET,0xff080d13,1.0f,0);
 if(SUCCEEDED(g_dev->BeginScene())) {
  // AvatarRenderer performs real D3D draw calls, so its tiled prepass must
  // run inside the active scene before the normal backbuffer batches begin.
  RenderAvatarTextures();
  Bind2DRenderer();
  if(g_state==STATE_MAIN_MENU)DrawMainMenu();
  else if(g_state==STATE_MAP_SELECT)DrawMapSelect();
  else if(g_state==STATE_MAP_EDITOR)DrawMapEditor();
  else {
   DrawPlayerView(0,0,SCREEN_W/2.0f);
   DrawPlayerView(1,SCREEN_W/2.0f,SCREEN_W/2.0f);
   Rect(SCREEN_W/2-1,0,2,SCREEN_H,0xff05080b);
  }
  FlushColorBatch();
  g_dev->EndScene();
 }
 g_dev->Present(NULL,NULL,NULL,NULL);
}
static HRESULT InitTextures() {
 HRESULT a=D3DXCreateTextureFromFileInMemory(g_dev,g_wallBmp,(UINT)sizeof(g_wallBmp),&g_wallTexture);
 HRESULT b=D3DXCreateTextureFromFileInMemory(g_dev,g_floorCeilingBmp,(UINT)sizeof(g_floorCeilingBmp),&g_floorTexture);
 if(FAILED(a))OutputDebugStringA("SplitFire360: embedded walls.bmp texture load failed\\n");
 if(FAILED(b))OutputDebugStringA("SplitFire360: embedded floorceiling.bmp texture load failed\\n");
 return FAILED(a)?a:b;
}
static int LoadPcmWave(const char* path,BYTE** outData,DWORD* outBytes,WAVEFORMATEX* outFmt) {
 HANDLE h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(h==INVALID_HANDLE_VALUE)return 0;
 DWORD size=GetFileSize(h,NULL),read=0;
 if(size<44||size>32*1024*1024){CloseHandle(h);return 0;}
 BYTE* file=(BYTE*)HeapAlloc(GetProcessHeap(),0,size);
 if(!file){CloseHandle(h);return 0;}
 if(!ReadFile(h,file,size,&read,NULL)||read!=size){HeapFree(GetProcessHeap(),0,file);CloseHandle(h);return 0;}
 CloseHandle(h);
 if(memcmp(file,"RIFF",4)||memcmp(file+8,"WAVE",4)){HeapFree(GetProcessHeap(),0,file);return 0;}
 DWORD pos=12,dataPos=0,dataBytes=0,fmtBytes=0,fmtPos=0;WAVEFORMATEX fmt;ZeroMemory(&fmt,sizeof(fmt));
 while(pos+8<=size){
  DWORD chunk=*(DWORD*)(file+pos+4),next=pos+8+chunk;if(next>size)break;
  if(!memcmp(file+pos,"fmt ",4)&&chunk>=16){fmtBytes=chunk;fmtPos=pos;memcpy(&fmt,file+pos+8,chunk<sizeof(fmt)?chunk:sizeof(fmt));}
  else if(!memcmp(file+pos,"data",4)){dataPos=pos+8;dataBytes=chunk;}
  pos=next+(chunk&1);
 }
 WORD format=fmt.wFormatTag;
 if(format==0xfffe&&fmtBytes>=40){WORD sub=(WORD)(*(DWORD*)(file+fmtPos+8+24));format=sub;}
 if((format!=WAVE_FORMAT_PCM&&format!=WAVE_FORMAT_IEEE_FLOAT)||!fmt.nChannels||fmt.nChannels>2||!fmt.nSamplesPerSec||!dataPos||!dataBytes||
    !(fmt.wBitsPerSample==8||fmt.wBitsPerSample==16||fmt.wBitsPerSample==24||fmt.wBitsPerSample==32)||
    (format==WAVE_FORMAT_IEEE_FLOAT&&fmt.wBitsPerSample!=32)){
  HeapFree(GetProcessHeap(),0,file);return 0;
 }
 DWORD inBytes=fmt.wBitsPerSample/8,frames=dataBytes/(inBytes*fmt.nChannels),convertedBytes=frames*fmt.nChannels*2;
 BYTE* audio=(BYTE*)HeapAlloc(GetProcessHeap(),0,convertedBytes);
 if(!audio){HeapFree(GetProcessHeap(),0,file);return 0;}
 DWORD i;for(i=0;i<frames*fmt.nChannels;i++){
  const BYTE* s=file+dataPos+i*inBytes;short value=0;
  if(format==WAVE_FORMAT_IEEE_FLOAT){float v=*(const float*)s;if(v>1.0f)v=1.0f;if(v< -1.0f)v=-1.0f;value=(short)(v*32767.0f);}
  else if(fmt.wBitsPerSample==8)value=(short)(((int)s[0]-128)<<8);
  else if(fmt.wBitsPerSample==16)value=*(const short*)s;
  else if(fmt.wBitsPerSample==24){long v=(long)((DWORD)s[0]|((DWORD)s[1]<<8)|((DWORD)s[2]<<16));if(v&0x800000)v|=(long)0xff000000;value=(short)(v>>8);}
  else value=(short)(*(const long*)s>>16);
  ((short*)audio)[i]=value;
 }
 HeapFree(GetProcessHeap(),0,file);
 ZeroMemory(outFmt,sizeof(*outFmt));outFmt->wFormatTag=WAVE_FORMAT_PCM;outFmt->nChannels=fmt.nChannels;
 outFmt->nSamplesPerSec=fmt.nSamplesPerSec;outFmt->wBitsPerSample=16;
 outFmt->nBlockAlign=fmt.nChannels*2;outFmt->nAvgBytesPerSec=outFmt->nSamplesPerSec*outFmt->nBlockAlign;
 *outData=audio;*outBytes=convertedBytes;return 1;
}
static void InitAudio() {
 HRESULT hr=XAudio2Create(&g_audio,0,XAUDIO2_DEFAULT_PROCESSOR);
 if(FAILED(hr)||!g_audio){OutputDebugStringA("SplitFire360: XAudio2 initialization failed\\n");return;}
 hr=g_audio->CreateMasteringVoice(&g_masterVoice);
 if(FAILED(hr)){OutputDebugStringA("SplitFire360: mastering voice creation failed\\n");return;}
 hr=g_audio->StartEngine();
 if(FAILED(hr)){OutputDebugStringA("SplitFire360: XAudio2 StartEngine failed\\n");return;}
 if(!LoadPcmWave("game:\\music.wav",&g_musicData,&g_musicBytes,&g_musicFormat))
  LoadPcmWave("music.wav",&g_musicData,&g_musicBytes,&g_musicFormat);
 if(g_musicData){
  hr=g_audio->CreateSourceVoice(&g_musicVoice,&g_musicFormat);
  if(SUCCEEDED(hr)&&g_musicVoice){
   XAUDIO2_BUFFER mb;ZeroMemory(&mb,sizeof(mb));mb.AudioBytes=g_musicBytes;mb.pAudioData=g_musicData;mb.Flags=XAUDIO2_END_OF_STREAM;mb.LoopCount=XAUDIO2_LOOP_INFINITE;
   hr=g_musicVoice->SubmitSourceBuffer(&mb,NULL);
   if(SUCCEEDED(hr))hr=g_musicVoice->Start(0);
   if(FAILED(hr))OutputDebugStringA("SplitFire360: music voice submit/start failed\\n");
   else OutputDebugStringA("SplitFire360: looping music started\\n");
  }else OutputDebugStringA("SplitFire360: music source voice creation failed\\n");
 }else OutputDebugStringA("SplitFire360: music.wav not found or unsupported; check XDK deployment\\n");
 if(!LoadPcmWave("game:\\spellcast.wav",&g_spellData,&g_spellBytes,&g_spellFormat))
  LoadPcmWave("spellcast.wav",&g_spellData,&g_spellBytes,&g_spellFormat);
 if(g_spellData){
  hr=g_audio->CreateSourceVoice(&g_spellVoice,&g_spellFormat);
  if(FAILED(hr))OutputDebugStringA("SplitFire360: spell source voice creation failed\\n");
  else OutputDebugStringA("SplitFire360: spell sound loaded\\n");
 }else OutputDebugStringA("SplitFire360: spellcast.wav not found or unsupported; check XDK deployment\\n");
}
static HRESULT InitD3D() {
 D3DPRESENT_PARAMETERS pp;
 g_d3d=Direct3DCreate9(D3D_SDK_VERSION);
 if(!g_d3d)return E_FAIL;
 ZeroMemory(&pp,sizeof(pp));
 pp.BackBufferWidth=SCREEN_W; pp.BackBufferHeight=SCREEN_H;
 pp.BackBufferFormat=D3DFMT_X8R8G8B8; pp.BackBufferCount=2;
 pp.MultiSampleType=D3DMULTISAMPLE_NONE;
 pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
 pp.hDeviceWindow=NULL; pp.Windowed=FALSE;
 pp.EnableAutoDepthStencil=FALSE;
 pp.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
 HRESULT hr=g_d3d->CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&g_dev);
 if(SUCCEEDED(hr)) {
  // Native XDK avatar target path used by Freestyle Dash: 512x256 4x-MSAA
  // EDRAM surface, two 256px tiles, and one 512x512 resolve texture per user.
  D3DSURFACE_PARAMETERS avatarParams={0};
  HRESULT avatarHr=g_dev->CreateRenderTarget(512,256,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_4_SAMPLES,0,0,&g_avatarRenderSurface,&avatarParams);
  if(SUCCEEDED(avatarHr)) {
   avatarParams.Base=g_avatarRenderSurface->Size/GPU_EDRAM_TILE_SIZE;
   avatarParams.HierarchicalZBase=0;
   avatarHr=g_dev->CreateDepthStencilSurface(512,256,D3DFMT_D24S8,D3DMULTISAMPLE_4_SAMPLES,0,0,&g_avatarDepthSurface,&avatarParams);
  }
  if(SUCCEEDED(avatarHr)) {
   avatarHr=g_dev->CreateTexture(512,512,1,0,D3DFMT_LE_A8R8G8B8,D3DPOOL_DEFAULT,&g_avatarTexture[0],NULL);
   if(SUCCEEDED(avatarHr))avatarHr=g_dev->CreateTexture(512,512,1,0,D3DFMT_LE_A8R8G8B8,D3DPOOL_DEFAULT,&g_avatarTexture[1],NULL);
  }
  if(FAILED(avatarHr))OutputDebugStringA("SplitFire360: native avatar render targets unavailable\\n");
  else OutputDebugStringA("SplitFire360: native avatar render targets ready\\n");
  hr=Init2DRenderer();
  if(FAILED(hr)) OutputDebugStringA("SplitFire360: renderer initialization failed\n");
  else { HRESULT textureHr=InitTextures(); if(FAILED(textureHr))OutputDebugStringA("SplitFire360: one or more textures unavailable; raycast fallback enabled\\n"); }
 }
 if(FAILED(hr)) OutputDebugStringA("SplitFire360: Direct3D device initialization failed\n");
 return hr;
}
void __cdecl main() {
 if(FAILED(InitD3D()))return;
 InitAudio();
 InitGame();
 while(1) { UpdateGame(); Render(); }
}
