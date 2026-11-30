#include <xtl.h>
#include <d3d9.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

// SplitFire 360 - compact, asset-free local multiplayer shooter.
static IDirect3D9* g_d3d = NULL;
static IDirect3DDevice9* g_dev = NULL;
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
 BYTE oldAnalog[8];
};
static HANDLE g_padHandle[2]={NULL,NULL};
static Player g_p[2];
static Pad g_pad[2];
static DWORD g_lastTick=0;
static int g_started=0;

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
static void ResetPlayer(int n) {
 Player* p=&g_p[n];
 p->x=(n==0)?1.5f:14.5f;
 p->y=(n==0)?1.5f:14.5f;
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
 g_started=0; g_state=STATE_MAIN_MENU; g_menuChoice=0; g_mapChoice=0;
 ResetCustomMap(); LoadMap(0);
}
static int Pressed(int n, WORD mask) {
 return (g_pad[n].state.Gamepad.wButtons & mask) && !(g_pad[n].oldButtons & mask);
}
static int AnalogPressed(int n,int button) {
 return g_pad[n].state.Gamepad.bAnalogButtons[button]>0x7f && g_pad[n].oldAnalog[button]<=0x7f;
}
static int PressA(int n) { return AnalogPressed(n,0); }
static int PressB(int n) { return AnalogPressed(n,1); }
static int PressX(int n) { return AnalogPressed(n,2); }
static int PressY(int n) { return AnalogPressed(n,3); }
static int TriggerDown(int n) { return g_pad[n].state.Gamepad.bAnalogButtons[7]>35; }
static void InitPads() {
 DWORD connected;
 int i;
 XInitDevices(0,NULL);
 connected=XGetDevices(XDEVICE_TYPE_GAMEPAD);
 for(i=0;i<2;i++) {
  if(connected & (1<<i))
   g_padHandle[i]=XInputOpen(XDEVICE_TYPE_GAMEPAD,i,XDEVICE_NO_SLOT,NULL);
 }
}
static void ReadPads() {
 DWORD inserted=0,removed=0;
 int i;
 XGetDeviceChanges(XDEVICE_TYPE_GAMEPAD,&inserted,&removed);
 for(i=0;i<2;i++) {
  if(removed & (1<<i)) {
   if(g_padHandle[i])CloseHandle(g_padHandle[i]);
   g_padHandle[i]=NULL;
  }
  if(inserted & (1<<i)) {
   if(g_padHandle[i])CloseHandle(g_padHandle[i]);
   g_padHandle[i]=XInputOpen(XDEVICE_TYPE_GAMEPAD,i,XDEVICE_NO_SLOT,NULL);
  }
  g_pad[i].oldButtons=g_pad[i].state.Gamepad.wButtons;
  memcpy(g_pad[i].oldAnalog,g_pad[i].state.Gamepad.bAnalogButtons,8);
  ZeroMemory(&g_pad[i].state,sizeof(XINPUT_STATE));
  if(g_padHandle[i])XInputGetState(g_padHandle[i],&g_pad[i].state);
 }
}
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
 float wall=RayDistance(p->x,p->y,target,NULL);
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
 if(g_state==STATE_WEAPON_SELECT) {
  if(Pressed(n,XINPUT_GAMEPAD_DPAD_LEFT))CycleWeapon(p,-1);
  if(Pressed(n,XINPUT_GAMEPAD_DPAD_RIGHT))CycleWeapon(p,1);
  if(PressY(n))p->mode=1-p->mode;
  if(PressA(n))p->ready=1;
  return;
 }
 if(g_state!=STATE_MATCH)return;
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
 if(fabsf(rx)<0.22f && fabsf(ry)<0.22f) { rx=0; ry=0; }
 if(rx!=0 || ry!=0)p->angle=atan2f(-ry,rx);
 float forward=ly;
 float strafe=lx;
 float nx=p->x+(cosf(p->angle)*forward-sinf(p->angle)*strafe)*3.2f*dt;
 float ny=p->y+(sinf(p->angle)*forward+cosf(p->angle)*strafe)*3.2f*dt;
 if(!HitWall(nx+((nx>p->x)?0.20f:-0.20f),p->y))p->x=nx;
 if(!HitWall(p->x,ny+((ny>p->y)?0.20f:-0.20f)))p->y=ny;
 if(TriggerDown(n))Shoot(n,now);
}
static void Draw2D(Player* p,int enemyIndex,float offset,float w,float h) {
 int x,y; float cell=((w<h-75.0f)?w:(h-75.0f))/MAP_H;
 float ox=offset+(w-MAP_W*cell)*0.5f,oy=38.0f;
 Rect(offset,0,w,h,0xff101923);
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++) {
  DWORD c=IsWall(x,y)?0xff596777:0xff202e39;
  Rect(ox+x*cell,oy+y*cell,cell-1,cell-1,c);
 }
 Player* e=&g_p[enemyIndex];
 if(e->alive && CanSee(p,e)) {
  Rect(ox+e->x*cell-cell*0.18f,oy+e->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xffff5555);
 }
 Rect(ox+p->x*cell-cell*0.18f,oy+p->y*cell-cell*0.18f,cell*0.36f,cell*0.36f,0xff55dfff);
 for(int k=1;k<=5;k++) {
  float fx=p->x+cosf(p->angle)*0.12f*k;
  float fy=p->y+sinf(p->angle)*0.12f*k;
  Rect(ox+fx*cell-1.5f,oy+fy*cell-1.5f,3,3,0xffffffff);
 }
}
static void DrawRaycast(Player* p,int enemyIndex,float offset,float w,float h) {
 int col,side; float horizon=h*0.49f;
 Rect(offset,0,w,h,0xff263b55);
 Rect(offset,horizon,w,h-horizon,0xff30302c);
 for(col=0;col<(int)w;col+=4) {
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
  Rect(offset+(float)col,top,4.2f,wallH,c);
 }
 Player* e=&g_p[enemyIndex];
 if(e->alive) {
  float dx=e->x-p->x,dy=e->y-p->y;
  float d=sqrtf(dx*dx+dy*dy);
  float a=NormAngle(atan2f(dy,dx)-p->angle);
  float wall=RayDistance(p->x,p->y,atan2f(dy,dx),NULL);
  if(d<wall && fabsf(a)<0.72f) {
   float sx=offset+w*0.5f+(a/1.12f)*w;
   float size=(h*0.48f)/d;
   if(size>h*0.65f)size=h*0.65f;
   Rect(sx-size*0.22f,horizon-size*0.5f,size*0.44f,size,0xffd84b4b);
  }
 }
 // Crosshair
 Rect(offset+w*0.5f-9,horizon-1,18,2,0xffffffff);
 Rect(offset+w*0.5f-1,horizon-9,2,18,0xffffffff);
 // Weapon silhouette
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

static void DrawHealth(Player* p,float offset,float w) {
 Rect(offset+14,12,w-28,10,0xff343c45);
 Rect(offset+14,12,(w-28)*(p->hp/100.0f),10,p->hp>35?0xff38c878:0xffe34c4c);
 Rect(offset+14,27,(w-28)*(p->ammo/(float)WeaponMag(p->weapon)),5,0xffe5c15c);
 DrawString(p->weapon==WEAPON_SHOTGUN?"SHOTGUN":(p->weapon==WEAPON_SNIPER?"SNIPER":"ASSAULT RIFLE"),offset+14,42,2.0f,0xffffffff);
 {
  char ammoText[12];
  sprintf(ammoText,"%d",p->ammo);
  DrawString(ammoText,offset+14,57,2.0f,0xffe5c15c);
 }
}
static void DrawMenuPanel(int n,float offset,float w,float h) {
 Player* p=&g_p[n];
 DWORD accent=n==0?0xff38bde8:0xffef9a45;
 Rect(offset,0,w,h,0xff101923);
 Rect(offset+30,35,w-60,h-70,0xff1d2a36);
 Rect(offset+30,35,w-60,8,accent);
 DrawString(n==0?"PLAYER 1":"PLAYER 2",offset+65,65,5.0f,0xffffffff);
 DrawString("CHOOSE WEAPON",offset+65,105,3.0f,0xffd5e0e8);
 // Three weapon cards
 Rect(offset+60,145,w-120,64,p->weapon==WEAPON_SHOTGUN?accent:0xff344452);
 DrawString("SHOTGUN",offset+90,165,5.0f,0xffffffff);
 Rect(offset+60,225,w-120,64,p->weapon==WEAPON_AR?accent:0xff344452);
 DrawString("ASSAULT RIFLE",offset+90,245,4.0f,0xffffffff);
 Rect(offset+60,305,w-120,64,p->weapon==WEAPON_SNIPER?accent:0xff344452);
 DrawString("SNIPER",offset+90,325,5.0f,0xffffffff);
 // Mode selector
 Rect(offset+60,405,(w-140)*0.5f,48,p->mode==0?accent:0xff344452);
 DrawString("RAYCAST",offset+80,421,3.0f,0xffffffff);
 Rect(offset+80+(w-140)*0.5f,405,(w-140)*0.5f,48,p->mode==1?accent:0xff344452);
 DrawString("2D",offset+100+(w-140)*0.5f,421,4.0f,0xffffffff);
 Rect(offset+60,500,w-120,18,p->ready?0xff39c978:0xff5b6670);
 DrawString(p->ready?"READY":"PRESS A TO READY",offset+65,540,3.0f,0xffffffff);
 DrawString("Y SWITCH VIEW",offset+65,575,2.0f,0xffaab8c5);
 DrawString("DPAD SELECT WEAPON",offset+65,595,2.0f,0xffaab8c5);
 DrawString("LS MOVE RS TURN RT FIRE B RELOAD",offset+65,625,2.0f,0xffaab8c5);
}
static void DrawPlayerView(int n,float x,float w) {
 Player* p=&g_p[n];
 if(g_state==STATE_WEAPON_SELECT) { DrawMenuPanel(n,x,w,(float)SCREEN_H); return; }
 if(p->mode==0)DrawRaycast(p,1-n,x,w,(float)SCREEN_H);
 else Draw2D(p,1-n,x,w,(float)SCREEN_H);
 DrawHealth(p,x,w);
 if(!p->alive)Rect(x+w*0.25f,SCREEN_H*0.43f,w*0.5f,40,0xff9d2424);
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
 DrawString("P1 DPAD SELECT A CONFIRM",170,590,3.0f,0xffaab8c5);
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
 if(g_state==STATE_MAIN_MENU) {
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_UP))g_menuChoice=(g_menuChoice+2)%3;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_DOWN))g_menuChoice=(g_menuChoice+1)%3;
  if(PressA(0)) {
   if(g_menuChoice==0) { g_state=STATE_WEAPON_SELECT; g_started=0; g_p[0].ready=g_p[1].ready=0; }
   else if(g_menuChoice==1) { g_state=STATE_MAP_SELECT; g_mapChoice=0; }
   else { ResetCustomMap(); g_editorX=1; g_editorY=1; g_state=STATE_MAP_EDITOR; }
  }
 } else if(g_state==STATE_MAP_SELECT) {
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_UP))g_mapChoice=(g_mapChoice+4)%5;
  if(Pressed(0,XINPUT_GAMEPAD_DPAD_DOWN))g_mapChoice=(g_mapChoice+1)%5;
  if(PressB(0))g_state=STATE_MAIN_MENU;
  if(PressA(0)) {
   if(g_mapChoice<3) { LoadMap(g_mapChoice); g_state=STATE_WEAPON_SELECT; g_p[0].ready=g_p[1].ready=0; }
   else if(g_mapChoice==3) { LoadCustomMap(); g_state=STATE_WEAPON_SELECT; g_p[0].ready=g_p[1].ready=0; }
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
  if(g_p[0].ready && g_p[1].ready) { g_state=STATE_MATCH; g_started=1; ResetPlayer(0); ResetPlayer(1); }
 } else if(g_state==STATE_MATCH) {
  if(Pressed(0,XINPUT_GAMEPAD_BACK)) { g_state=STATE_MAIN_MENU; g_started=0; g_p[0].ready=g_p[1].ready=0; }
  else { UpdatePlayer(0,now,dt); UpdatePlayer(1,now,dt); }
 }
}
static void Render() {
 g_dev->Clear(0,NULL,D3DCLEAR_TARGET,0xff080d13,1.0f,0);
 if(SUCCEEDED(g_dev->BeginScene())) {
  if(g_state==STATE_MAIN_MENU)DrawMainMenu();
  else if(g_state==STATE_MAP_SELECT)DrawMapSelect();
  else if(g_state==STATE_MAP_EDITOR)DrawMapEditor();
  else {
   DrawPlayerView(0,0,SCREEN_W/2.0f);
   DrawPlayerView(1,SCREEN_W/2.0f,SCREEN_W/2.0f);
   Rect(SCREEN_W/2-1,0,2,SCREEN_H,0xff05080b);
  }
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
 HRESULT hr=g_d3d->CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&g_dev);
 if(SUCCEEDED(hr)) {
  g_dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
  g_dev->SetRenderState(D3DRS_ZENABLE,FALSE);
  g_dev->SetRenderState(D3DRS_LIGHTING,FALSE);
 }
 return hr;
}
void __cdecl main() {
 InitPads();
 if(FAILED(InitD3D()))return;
 InitGame();
 while(1) { UpdateGame(); Render(); }
}
