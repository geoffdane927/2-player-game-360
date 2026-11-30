#include <xtl.h>
#include <xinput.h>
#include <d3d9.h>
#include <math.h>
#include <string.h>

#pragma comment(lib, "xapilib.lib")
#pragma comment(lib, "d3d9.lib")

// SplitFire 360 - compact, asset-free local multiplayer shooter.
static IDirect3D9* g_d3d = NULL;
static IDirect3DDevice9* g_dev = NULL;
static const int SCREEN_W = 1280, SCREEN_H = 720;
static const float PI = 3.1415926535f;
static const int MAP_W = 16, MAP_H = 16;
static const char* g_map[MAP_H] = {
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

enum { WEAPON_SHOTGUN=0, WEAPON_AR=1, WEAPON_SNIPER=2 };
struct Player {
 float x,y,angle;
 int hp, weapon, ammo, reserve;
 int mode, ready, alive;
 DWORD nextShot, respawnAt, reloadAt;
 int reloading;
};
struct Pad {
 XINPUT_STATE state;
 WORD oldButtons;
 BYTE oldA, oldB, oldX, oldY, oldRT;
};
static Player g_p[2];
static Pad g_pad[2];
static DWORD g_lastTick=0;
static int g_started=0;
static int g_winner=-1;

struct Vtx { float x,y,z,rhw; DWORD color; };
static void Rect(float x,float y,float w,float h,DWORD c) {
 Vtx v[4];
 v[0].x=x;   v[0].y=y;   v[0].z=0; v[0].rhw=1; v[0].color=c;
 v[1].x=x+w; v[1].y=y;   v[1].z=0; v[1].rhw=1; v[1].color=c;
 v[2].x=x;   v[2].y=y+h; v[2].z=0; v[2].rhw=1; v[2].color=c;
 v[3].x=x+w; v[3].y=y+h; v[3].z=0; v[3].rhw=1; v[3].color=c;
 g_dev->SetTexture(0,NULL);
 g_dev->SetVertexShader(NULL);
 g_dev->SetPixelShader(NULL);
 g_dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
 g_dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(Vtx));
}
static DWORD Shade(DWORD c,float k) {
 int r=(int)(((c>>16)&255)*k), g=(int)(((c>>8)&255)*k), b=(int)((c&255)*k);
 if(r>255)r=255; if(g>255)g=255; if(b>255)b=255;
 return 0xff000000 | (r<<16) | (g<<8) | b;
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
static void ResetPlayer(int n) {
 Player* p=&g_p[n];
 p->x=(n==0)?2.5f:13.5f;
 p->y=(n==0)?2.5f:13.5f;
 p->angle=(n==0)?0.65f:-2.5f;
 p->hp=100; p->alive=1; p->ammo=(p->weapon==WEAPON_SHOTGUN)?8:((p->weapon==WEAPON_AR)?30:5);
 p->reserve=(p->weapon==WEAPON_SHOTGUN)?32:((p->weapon==WEAPON_AR)?120:20);
 p->reloading=0; p->reloadAt=0; p->nextShot=0;
}
static void InitGame() {
 int i;
 for(i=0;i<2;i++) {
  g_p[i].weapon=WEAPON_AR; g_p[i].mode=0; g_p[i].ready=0;
  ResetPlayer(i);
 }
 g_started=0; g_winner=-1;
}
static int Pressed(int n, WORD mask) {
 return (g_pad[n].state.Gamepad.wButtons & mask) && !(g_pad[n].oldButtons & mask);
}
static int EdgeByte(BYTE now,BYTE old) { return now && !old; }
static void ReadPads() {
 int i;
 for(i=0;i<2;i++) {
  g_pad[i].oldButtons=g_pad[i].state.Gamepad.wButtons;
  g_pad[i].oldA=g_pad[i].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_A];
  g_pad[i].oldB=g_pad[i].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_B];
  g_pad[i].oldX=g_pad[i].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_X];
  g_pad[i].oldY=g_pad[i].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_Y];
  g_pad[i].oldRT=g_pad[i].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_RIGHT_TRIGGER];
  ZeroMemory(&g_pad[i].state,sizeof(XINPUT_STATE));
  XInputGetState(i,&g_pad[i].state);
 }
}
static int PressA(int n) { return EdgeByte(g_pad[n].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_A],g_pad[n].oldA); }
static int PressB(int n) { return EdgeByte(g_pad[n].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_B],g_pad[n].oldB); }
static int PressY(int n) { return EdgeByte(g_pad[n].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_Y],g_pad[n].oldY); }
static int TriggerDown(int n) { return g_pad[n].state.Gamepad.bAnalogButtons[XINPUT_GAMEPAD_RIGHT_TRIGGER]>35; }
static void CycleWeapon(Player* p,int dir) {
 p->weapon=(p->weapon+dir+3)%3;
 p->ammo=(p->weapon==WEAPON_SHOTGUN)?8:((p->weapon==WEAPON_AR)?30:5);
 p->reserve=(p->weapon==WEAPON_SHOTGUN)?32:((p->weapon==WEAPON_AR)?120:20);
 p->reloading=0;
}
static int WeaponMag(int w) { return w==WEAPON_SHOTGUN?8:(w==WEAPON_AR?30:5); }
static DWORD WeaponDelay(int w) { return w==WEAPON_SHOTGUN?700:(w==WEAPON_AR?125:950); }
static void StartReload(Player* p,DWORD now) {
 if(!p->reloading && p->ammo<WeaponMag(p->weapon) && p->reserve>0) {
  p->reloading=1;
  p->reloadAt=now+(p->weapon==WEAPON_SHOTGUN?1050:(p->weapon==WEAPON_AR?1350:1700));
 }
}
static void UpdateReload(Player* p,DWORD now) {
 if(p->reloading && (LONG)(now-p->reloadAt)>=0) {
  int need=WeaponMag(p->weapon)-p->ammo;
  if(need>p->reserve)need=p->reserve;
  p->ammo+=need; p->reserve-=need; p->reloading=0;
 }
}
static float RayDistance(float x,float y,float a,int* wallType) {
 float dx=cosf(a),dy=sinf(a);
 int mapX=(int)floorf(x),mapY=(int)floorf(y);
 float deltaX=(dx==0)?1e30f:fabsf(1.0f/dx);
 float deltaY=(dy==0)?1e30f:fabsf(1.0f/dy);
 int stepX,stepY,side=0;
 float sideX,sideY;
 if(dx<0){stepX=-1;sideX=(x-mapX)*deltaX;}else{stepX=1;sideX=(mapX+1.0f-x)*deltaX;}
 if(dy<0){stepY=-1;sideY=(y-mapY)*deltaY;}else{stepY=1;sideY=(mapY+1.0f-y)*deltaY;}
 while(1) {
  if(sideX<sideY){sideX+=deltaX;mapX+=stepX;side=0;}
  else{sideY+=deltaY;mapY+=stepY;side=1;}
  if(IsWall(mapX,mapY))break;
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
static void Damage(Player* p,int amount,DWORD now) {
 p->hp-=amount;
 if(p->hp<=0) {
  p->hp=0; p->alive=0; p->respawnAt=now+2300;
 }
}
static void Shoot(int n,DWORD now) {
 Player* p=&g_p[n]; Player* enemy=&g_p[1-n];
 if(!p->alive||p->reloading||(LONG)(now-p->nextShot)<0)return;
 if(p->ammo<=0){StartReload(p,now);return;}
 p->ammo--;
 p->nextShot=now+WeaponDelay(p->weapon);
 if(!enemy->alive)return;
 float dx=enemy->x-p->x,dy=enemy->y-p->y;
 float dist=sqrtf(dx*dx+dy*dy);
 float target=atan2f(dy,dx);
 float diff=fabsf(NormAngle(target-p->angle));
 float wall=RayDistance(p->x,p->y,p->angle,NULL);
 if(dist>=wall || diff>0.12f+(p->weapon==WEAPON_SHOTGUN?0.22f:0.0f))return;
 if(p->weapon==WEAPON_SHOTGUN) {
  if(dist<5.0f)Damage(enemy,55,now);
  else if(dist<8.0f)Damage(enemy,25,now);
 } else if(p->weapon==WEAPON_SNIPER) {
  if(diff<0.065f)Damage(enemy,100,now);
 } else {
  if(dist<12.0f)Damage(enemy,27,now);
  else Damage(enemy,15,now);
 }
}
static void UpdatePlayer(int n,DWORD now,float dt) {
 Player* p=&g_p[n];
 XINPUT_GAMEPAD* pad=&g_pad[n].state.Gamepad;
 if(!g_started) {
  if(Pressed(n,XINPUT_GAMEPAD_DPAD_LEFT))CycleWeapon(p,-1);
  if(Pressed(n,XINPUT_GAMEPAD_DPAD_RIGHT))CycleWeapon(p,1);
  if(PressY(n))p->mode=1-p->mode;
  if(PressA(n))p->ready=1;
  return;
 }
 if(!p->alive) {
  if((LONG)(now-p->respawnAt)>=0)ResetPlayer(n);
  return;
 }
 if(PressY(n))p->mode=1-p->mode;
 if(Pressed(n,XINPUT_GAMEPAD_DPAD_LEFT))CycleWeapon(p,-1);
 if(Pressed(n,XINPUT_GAMEPAD_DPAD_RIGHT))CycleWeapon(p,1);
 if(PressB(n))StartReload(p,now);
 UpdateReload(p,now);
 float lx=pad->sThumbLX/32767.0f,ly=pad->sThumbLY/32767.0f;
 float rx=pad->sThumbRX/32767.0f,ry=pad->sThumbRY/32767.0f;
 if(fabsf(lx)<0.18f)lx=0; if(fabsf(ly)<0.18f)ly=0;
 if(fabsf(rx)<0.22f)rx=0; if(fabsf(ry)<0.22f)ry=0;
 float turn=rx;
 if(turn==0 && fabsf(lx)>0.05f)turn=lx*0.55f;
 p->angle=NormAngle(p->angle+turn*2.4f*dt);
 float forward=ly;
 float strafe=(pad->wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)?lx:0.0f;
 float nx=p->x+(cosf(p->angle)*forward-sinf(p->angle)*strafe)*3.2f*dt;
 float ny=p->y+(sinf(p->angle)*forward+cosf(p->angle)*strafe)*3.2f*dt;
 if(!HitWall(nx+((nx>p->x)?0.20f:-0.20f),p->y))p->x=nx;
 if(!HitWall(p->x,ny+((ny>p->y)?0.20f:-0.20f)))p->y=ny;
 if(TriggerDown(n))Shoot(n,now);
}
static void Draw2D(Player* p,int enemyIndex,float w,float h) {
 int x,y; float cell=(h-75.0f)/MAP_H;
 float ox=(w-MAP_W*cell)*0.5f,oy=38.0f;
 Rect(0,0,w,h,0xff101923);
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++) {
  DWORD c=IsWall(x,y)?0xff596777:0xff202e39;
  Rect(ox+x*cell,oy+y*cell,cell-1,cell-1,c);
 }
 Player* e=&g_p[enemyIndex];
 if(e->alive && CanSee(p,e)) {
  Rect(ox+e->x*cell-cell*0.18f,oy+e->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xffff5555);
 }
 Rect(ox+p->x*cell-cell*0.18f,oy+p->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xff55dfff);
}
static void DrawRaycast(Player* p,int enemyIndex,float w,float h) {
 int col,side; float horizon=h*0.49f;
 Rect(0,0,w,h,0xff263b55);
 Rect(0,horizon,w,h-horizon,0xff30302c);
 for(col=0;col<(int)w;col+=2) {
  float camera=((float)col/w-0.5f)*1.12f;
  float ray=p->angle+atanf(camera);
  float d=RayDistance(p->x,p->y,ray,&side);
  float corrected=d*cosf(ray-p->angle);
  if(corrected<0.05f)corrected=0.05f;
  float wallH=(h*0.72f)/corrected;
  if(wallH>h*1.5f)wallH=h*1.5f;
  float top=horizon-wallH*0.5f;
  DWORD c=side?0xff65717c:0xff9aa8b5;
  c=Shade(c,1.0f/(1.0f+corrected*0.12f));
  Rect((float)col,top,2.2f,wallH,c);
 }
 Player* e=&g_p[enemyIndex];
 if(e->alive) {
  float dx=e->x-p->x,dy=e->y-p->y;
  float d=sqrtf(dx*dx+dy*dy);
  float a=NormAngle(atan2f(dy,dx)-p->angle);
  float wall=RayDistance(p->x,p->y,atan2f(dy,dx),NULL);
  if(d<wall && fabsf(a)<0.72f) {
   float sx=w*0.5f+(a/1.12f)*w;
   float size=(h*0.48f)/d;
   if(size>h*0.65f)size=h*0.65f;
   Rect(sx-size*0.22f,horizon-size*0.5f,size*0.44f,size,0xffd84b4b);
  }
 }
 // Crosshair
 Rect(w*0.5f-9,horizon-1,18,2,0xffffffff);
 Rect(w*0.5f-1,horizon-9,2,18,0xffffffff);
 // Weapon silhouette
 Rect(w*0.5f-28,h-66,56,44,0xff111820);
 Rect(w*0.5f-8,h-84,16,24,0xff202b36);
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

static void DrawHealth(Player* p,float w) {
 Rect(14,12,w-28,10,0xff343c45);
 Rect(14,12,(w-28)*(p->hp/100.0f),10,p->hp>35?0xff38c878:0xffe34c4c);
 Rect(14,27,(w-28)*(p->ammo/(float)WeaponMag(p->weapon)),5,0xffe5c15c);
 DrawString(p->weapon==WEAPON_SHOTGUN?"SHOTGUN":(p->weapon==WEAPON_SNIPER?"SNIPER":"ASSAULT RIFLE"),14,42,2.0f,0xffffffff);
}
static void DrawMenuPanel(int n,float w,float h) {
 Player* p=&g_p[n];
 DWORD accent=n==0?0xff38bde8:0xffef9a45;
 Rect(0,0,w,h,0xff101923);
 Rect(30,35,w-60,h-70,0xff1d2a36);
 Rect(30,35,w-60,8,accent);
 DrawString(n==0?"PLAYER 1":"PLAYER 2",65,65,5.0f,0xffffffff);
 DrawString("CHOOSE WEAPON",65,105,3.0f,0xffd5e0e8);
 // Three weapon cards
 Rect(60,145,w-120,64,p->weapon==WEAPON_SHOTGUN?accent:0xff344452);
 DrawString("SHOTGUN",90,165,5.0f,0xffffffff);
 Rect(60,225,w-120,64,p->weapon==WEAPON_AR?accent:0xff344452);
 DrawString("ASSAULT RIFLE",90,245,4.0f,0xffffffff);
 Rect(60,305,w-120,64,p->weapon==WEAPON_SNIPER?accent:0xff344452);
 DrawString("SNIPER",90,325,5.0f,0xffffffff);
 // Mode selector
 Rect(60,405,(w-140)*0.5f,48,p->mode==0?accent:0xff344452);
 DrawString("RAYCAST",80,421,3.0f,0xffffffff);
 Rect(80+(w-140)*0.5f,405,(w-140)*0.5f,48,p->mode==1?accent:0xff344452);
 DrawString("2D",100+(w-140)*0.5f,421,4.0f,0xffffffff);
 Rect(60,500,w-120,18,p->ready?0xff39c978:0xff5b6670);
 DrawString(p->ready?"READY":"PRESS A TO READY",65,540,3.0f,0xffffffff);
 DrawString("Y SWITCH VIEW",65,575,2.0f,0xffaab8c5);
 DrawString("DPAD SELECT WEAPON",65,595,2.0f,0xffaab8c5);
}
static void DrawPlayerView(int n,float x,float w) {
 Player* p=&g_p[n];
 D3DVIEWPORT9 view;
 ZeroMemory(&view,sizeof(view));
 view.X=(DWORD)x; view.Y=0; view.Width=(DWORD)w; view.Height=SCREEN_H; view.MinZ=0.0f; view.MaxZ=1.0f;
 g_dev->SetViewport(&view);
 if(!g_started) { DrawMenuPanel(n,w,(float)SCREEN_H); return; }
 if(p->mode==0)DrawRaycast(p,1-n,w,(float)SCREEN_H);
 else Draw2D(p,1-n,w,(float)SCREEN_H);
 DrawHealth(p,w);
 if(!p->alive)Rect(w*0.25f,SCREEN_H*0.43f,w*0.5f,40,0xff9d2424);
}
static void UpdateGame() {
 DWORD now=GetTickCount();
 float dt=(g_lastTick==0)?0.016f:(now-g_lastTick)/1000.0f;
 g_lastTick=now; if(dt>0.05f)dt=0.05f;
 ReadPads();
 UpdatePlayer(0,now,dt); UpdatePlayer(1,now,dt);
 if(!g_started && g_p[0].ready && g_p[1].ready)g_started=1;
}
static void Render() {
 D3DVIEWPORT9 vp;
 g_dev->Clear(0,NULL,D3DCLEAR_TARGET,0xff080d13,1.0f,0);
 if(SUCCEEDED(g_dev->BeginScene())) {
  DrawPlayerView(0,0,SCREEN_W/2.0f);
  DrawPlayerView(1,SCREEN_W/2.0f,SCREEN_W/2.0f);
  ZeroMemory(&vp,sizeof(vp)); vp.X=SCREEN_W/2; vp.Y=0; vp.Width=2; vp.Height=SCREEN_H; vp.MinZ=0; vp.MaxZ=1;
  g_dev->SetViewport(&vp);
  Rect(0,0,2,SCREEN_H,0xff05080b);
  g_dev->EndScene();
 }
 g_dev->Present(NULL,NULL,NULL,NULL);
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
 return g_d3d->CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&g_dev);
}
void __cdecl main() {
 if(FAILED(InitD3D()))return;
 InitGame();
 while(1) { UpdateGame(); Render(); }
}
