#include <xtl.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

// SplitFire 360 - compact, asset-free local multiplayer shooter.
static IDirect3D9* g_d3d = NULL;
static IDirect3DDevice9* g_dev = NULL;
static IDirect3DVertexShader9* g_vertexShader=NULL;
static IDirect3DPixelShader9* g_pixelShader=NULL;
static IDirect3DVertexDeclaration9* g_vertexDecl=NULL;
static const char* g_vsSource =
 "struct VS_IN { float4 Pos : POSITION; float4 Col : COLOR0; };\n"
 "struct VS_OUT { float4 Pos : POSITION; float4 Col : TEXCOORD0; };\n"
 "VS_OUT main(VS_IN i) { VS_OUT o; o.Pos=i.Pos; o.Col=i.Col; return o; }\n";
static const char* g_psSource =
 "float4 main(float4 color : TEXCOORD0) : COLOR0 { return color; }\n";
static HRESULT Init2DRenderer() {
 ID3DXBuffer* code=NULL;
 ID3DXBuffer* errors=NULL;
 HRESULT hr;
 static const D3DVERTEXELEMENT9 decl[] = {
  {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
  {0,16,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0},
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
 hr=g_dev->CreateVertexDeclaration(decl,&g_vertexDecl);
 if(FAILED(hr)) { OutputDebugStringA("SplitFire360: CreateVertexDeclaration failed\n"); return hr; }
 return S_OK;
}
static void Bind2DRenderer() {
 g_dev->SetVertexShader(g_vertexShader);
 g_dev->SetPixelShader(g_pixelShader);
 g_dev->SetVertexDeclaration(g_vertexDecl);
 g_dev->SetRenderState(D3DRS_VIEWPORTENABLE,FALSE);
 g_dev->SetRenderState(D3DRS_ZENABLE,FALSE);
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

enum { WEAPON_PISTOL=0, WEAPON_SHOTGUN=1, WEAPON_AR=2, WEAPON_SNIPER=3 };
struct Player {
 float x,y,angle;
 int hp, weapon, ammo, reserve;
 int mode, ready, alive;
 DWORD nextShot, respawnAt, reloadAt;
 int reloading;
 int draftPending,cardChoice,cardOptions[3],cardCount;
 int mineLayer,wobblyAim,armor,vampire,piercing,regen,knockback,burst,explosive,shield,lifeSteal;
 int magBonus,extraLife,freeze,freezeShot,homing,deathBomb,rapidReload,scavenger,maxHp;
 float damageMult,moveMult,fireMult;
 DWORD lastRegen;
};
struct Pad {
 XINPUT_STATE state;
 WORD oldButtons;
};
static Player g_p[2];
static Pad g_pad[2];
static DWORD g_lastTick=0;
struct Mine { float x,y; int owner,damage,active; DWORD born; };
static Mine g_mines[24];
static DWORD g_rng=0x51f15e3d;

struct Vtx { float x,y,z,w; float r,g,b,a; };
static void Rect(float x,float y,float w,float h,DWORD c) {
 Vtx v[4];
 float r=((c>>16)&255)/255.0f;
 float g=((c>>8)&255)/255.0f;
 float b=(c&255)/255.0f;
 float a=((c>>24)&255)/255.0f;
 int i;
 for(i=0;i<4;i++) { v[i].z=0.0f; v[i].w=1.0f; v[i].r=r; v[i].g=g; v[i].b=b; v[i].a=a; }
 v[0].x=x;   v[0].y=y;
 v[1].x=x+w; v[1].y=y;
 v[2].x=x;   v[2].y=y+h;
 v[3].x=x+w; v[3].y=y+h;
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
 p->hp=p->maxHp>0?p->maxHp:100; p->alive=1; p->ammo=5+p->magBonus; p->reserve=999;
 p->reloading=0; p->reloadAt=0; p->nextShot=0;
 p->draftPending=0; p->cardChoice=0; p->cardCount=0; p->lastRegen=GetTickCount();
}
static void InitGame() {
 int i;
 for(i=0;i<2;i++) {
  ZeroMemory(&g_p[i],sizeof(Player));
  g_p[i].weapon=WEAPON_PISTOL; g_p[i].mode=0; g_p[i].ready=0;
  g_p[i].damageMult=1.0f; g_p[i].moveMult=1.0f; g_p[i].fireMult=1.0f; g_p[i].maxHp=100;
  ResetPlayer(i);
 }
 g_state=STATE_MAIN_MENU; g_menuChoice=0; g_mapChoice=0; g_rng=GetTickCount()^0x51f15e3d;
 ResetCustomMap(); LoadMap(0);
}
static void StartNewRun() {
 int i;
 for(i=0;i<2;i++) {
  int mode=g_p[i].mode;
  ZeroMemory(&g_p[i],sizeof(Player));
  g_p[i].weapon=WEAPON_PISTOL;g_p[i].mode=mode;
  g_p[i].damageMult=1.0f;g_p[i].moveMult=1.0f;g_p[i].fireMult=1.0f;g_p[i].maxHp=100;
  ResetPlayer(i);
 }
 ZeroMemory(g_mines,sizeof(g_mines));
}
static int Pressed(int n, WORD mask) {
 return (g_pad[n].state.Gamepad.wButtons & mask) && !(g_pad[n].oldButtons & mask);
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
static void CycleWeapon(Player* p,int dir) {
 p->weapon=(p->weapon+dir+3)%3;
 p->ammo=(p->weapon==WEAPON_SHOTGUN)?8:((p->weapon==WEAPON_AR)?30:5);
 p->reserve=(p->weapon==WEAPON_SHOTGUN)?32:((p->weapon==WEAPON_AR)?120:20);
 p->reloading=0;
}
static int WeaponMag(int w) { return 5; }
static DWORD WeaponDelay(int w) { return (DWORD)(420.0f); }
static void StartReload(Player* p,DWORD now) {
 if(!p->reloading && p->ammo<WeaponMag(p->weapon)+p->magBonus && p->reserve>0) {
  p->reloading=1;
  p->reloadAt=now+(p->rapidReload?0:1100);
 }
}
static void UpdateReload(Player* p,DWORD now) {
 if(p->reloading && (LONG)(now-p->reloadAt)>=0) {
  int need=WeaponMag(p->weapon)+p->magBonus-p->ammo;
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
static unsigned int RandNext() { g_rng^=g_rng<<13; g_rng^=g_rng>>17; g_rng^=g_rng<<5; return g_rng; }
static const char* g_cardNames[24]={
 "MINE LAYER","WOBBLY SIGHTS","GLASS CANNON","SPEED DEMON","HEAVY CALIBER","QUICKDRAW",
 "EXTENDED MAG","VITALITY","KEVLAR","VAMPIRE","WALL PIERCER","FROST SHOT",
 "KNOCKBACK","REGENERATOR","BURST FIRE","BLAST MINE","ENERGY SHIELD","LAST STAND",
 "HOMING ROUND","DEATH BOMB","RAPID RELOAD","SCAVENGER","DOUBLE TROUBLE","ADRENALINE"
};
static const char* g_cardDesc[24]={
 "HALF BULLET DAMAGE; SHOT PLANTS A VISIBLE MINE", "AIM WANDERS 30 DEGREES; DEAL DOUBLE DAMAGE",
 "DEAL 2X DAMAGE; MAX HEALTH FALLS TO 65", "MOVE 45 PERCENT FASTER", "DEAL 50 PERCENT MORE DAMAGE",
 "FIRE 35 PERCENT FASTER", "MAGAZINE HOLDS 8 SHOTS", "MAX HEALTH INCREASES TO 150",
 "TAKE HALF DAMAGE", "HEAL FOR 20 PERCENT OF DAMAGE DEALT", "BULLETS PASS THROUGH WALLS",
 "HITS SLOW THE ENEMY", "HITS SHOVE THE ENEMY BACK", "REGENERATE 3 HEALTH EACH SECOND",
 "EACH SHOT FIRES A QUICK FOLLOWUP", "MINES HAVE A LARGER BLAST", "BLOCK THE NEXT HIT AFTER RESPAWN",
 "SURVIVE ONE LETHAL HIT PER LIFE", "BULLETS CURVE TOWARD THE ENEMY", "DROP A MINE WHEN YOU DIE",
 "RELOAD INSTANTLY", "KILLS REFILL YOUR MAGAZINE", "BULLETS DEAL 25 PERCENT EXTRA DAMAGE",
 "MOVING QUICKLY BUILDS BONUS DAMAGE"
};
static void MakeDraft(Player* p) {
 int i,j;
 p->cardCount=3; p->cardChoice=0;
 for(i=0;i<3;i++) {
  int id;
  do { id=(int)(RandNext()%24); for(j=0;j<i;j++)if(p->cardOptions[j]==id)break; } while(j<i);
  p->cardOptions[i]=id;
 }
 p->draftPending=1;
}
static void ApplyCard(Player* p,int id) {
 switch(id) {
 case 0:p->mineLayer=1;break;
 case 1:p->wobblyAim=1;p->damageMult*=2.0f;break;
 case 2:p->damageMult*=2.0f;p->maxHp=65;p->hp=65;break;
 case 3:p->moveMult*=1.45f;break;
 case 4:p->damageMult*=1.5f;break;
 case 5:p->fireMult*=1.55f;break;
 case 6:p->magBonus+=3;p->ammo+=3;break;
 case 7:p->maxHp+=50;p->hp+=50;if(p->hp>p->maxHp)p->hp=p->maxHp;break;
 case 8:p->armor=1;break;
 case 9:p->vampire=1;break;
 case 10:p->piercing=1;break;
 case 11:p->freezeShot=1;break;
 case 12:p->knockback=1;break;
 case 13:p->regen=1;break;
 case 14:p->burst=1;break;
 case 15:p->explosive=1;break;
 case 16:p->shield=1;break;
 case 17:p->extraLife=1;break;
 case 18:p->homing=1;break;
 case 19:p->deathBomb=1;break;
 case 20:p->rapidReload=1;break;
 case 21:p->scavenger=1;break;
 case 22:p->damageMult*=1.25f;p->burst=1;break;
 case 23:p->moveMult*=1.2f;p->damageMult*=1.2f;break;
 }
 p->draftPending=0;
 p->alive=1;
 p->hp=p->maxHp>0?p->maxHp:100;
 p->x=(p==&g_p[0])?1.5f:14.5f; p->y=(p==&g_p[0])?1.5f:14.5f;
 p->ammo=WeaponMag(p->weapon)+p->magBonus; p->reloading=0; p->nextShot=0;
 if(p->shield)p->shield=2;
}
static void Damage(Player* p,int amount,DWORD now) {
 if(p->shield>0) { p->shield=0; return; }
 if(p->armor)amount=(amount+1)/2;
 p->hp-=amount;
 if(p->hp<=0) {
  if(p->extraLife) { p->extraLife=0; p->hp=1; return; }
  p->hp=0; p->alive=0;
  if(p->deathBomb) {
   int i; for(i=0;i<24;i++)if(g_mines[i].active && g_mines[i].owner==(int)(p-&g_p[0])) { g_mines[i].active=0; }
   for(i=0;i<24;i++)if(!g_mines[i].active) { g_mines[i].x=p->x;g_mines[i].y=p->y;g_mines[i].owner=(int)(p-&g_p[0]);g_mines[i].damage=45;g_mines[i].active=1;g_mines[i].born=now;break; }
  }
  MakeDraft(p);
 }
}
static void Shoot(int n,DWORD now) {
 Player* p=&g_p[n]; Player* enemy=&g_p[1-n];
 if(!p->alive||p->draftPending||p->reloading||(LONG)(now-p->nextShot)<0)return;
 if(p->ammo<=0){StartReload(p,now);return;}
 p->ammo--;
 p->nextShot=now+(DWORD)(WeaponDelay(p->weapon)/p->fireMult);
 // Shots can still plant mines while the opponent is choosing a card.
 float dx=enemy->x-p->x,dy=enemy->y-p->y;
 float dist=sqrtf(dx*dx+dy*dy);
 float target=atan2f(dy,dx);
 float aim=p->angle;
 if(p->wobblyAim)aim=NormAngle(aim+sinf((float)now*0.012f+(float)(p-&g_p[0])*2.3f)*0.523599f);
 float diff=fabsf(NormAngle(target-aim));
 float wall=RayDistance(p->x,p->y,aim,NULL);
 int hit=(enemy->alive && dist<wall && diff<(p->homing?0.32f:0.10f));
 if(enemy->alive && p->piercing && diff<0.10f)hit=1;
 if(hit) {
  int damage=(int)(20.0f*p->damageMult);
  if(p->mineLayer)damage=(damage+1)/2;
  if(p->homing)damage=(int)(damage*1.15f);
  Damage(enemy,damage,now);
  if(p->vampire) { p->hp+=damage/5;if(p->hp>p->maxHp)p->hp=p->maxHp; }
  if(p->freezeShot)enemy->freeze=90;
  if(p->knockback) { enemy->x+=cosf(target)*0.35f;enemy->y+=sinf(target)*0.35f; }
  if(p->scavenger && !enemy->alive)p->ammo=WeaponMag(p->weapon)+p->magBonus;
 }
 if(p->mineLayer || p->explosive) {
  int i; float place=dist<5.0f?dist:5.0f;
  float wallDistance=RayDistance(p->x,p->y,aim,NULL);
  if(place>wallDistance-0.15f)place=wallDistance-0.15f;
  if(place>0.45f) {
  for(i=0;i<24;i++)if(!g_mines[i].active) {
   g_mines[i].x=p->x+cosf(aim)*place;g_mines[i].y=p->y+sinf(aim)*place;
   g_mines[i].owner=n;g_mines[i].damage=(int)(10.0f*p->damageMult);g_mines[i].active=1;g_mines[i].born=now;break;
  }
  }
 }
 if(p->burst && hit && enemy->alive)Damage(enemy,10,now);

}
static void UpdatePlayer(int n,DWORD now,float dt) {
 Player* p=&g_p[n];
 XINPUT_GAMEPAD* pad=&g_pad[n].state.Gamepad;
 if(g_state==STATE_WEAPON_SELECT) {
  if(PressY(n))p->mode=1-p->mode;
  if(PressA(n))p->ready=1;
  return;
 }
 if(g_state!=STATE_MATCH)return;
 if(!p->alive) {
  if(p->draftPending) {
   if(Pressed(n,XINPUT_GAMEPAD_DPAD_LEFT))p->cardChoice=(p->cardChoice+2)%3;
   if(Pressed(n,XINPUT_GAMEPAD_DPAD_RIGHT))p->cardChoice=(p->cardChoice+1)%3;
   if(PressA(n))ApplyCard(p,p->cardOptions[p->cardChoice]);
  }
  return;
 }
 if(PressY(n))p->mode=1-p->mode;
 if(p->freeze>0)p->freeze--;
 if(p->regen && (DWORD)(now-p->lastRegen)>=1000) { if(p->hp<p->maxHp) { p->hp+=3;if(p->hp>p->maxHp)p->hp=p->maxHp; } p->lastRegen=now; }
 if(PressB(n))StartReload(p,now);
 UpdateReload(p,now);
 float lx=pad->sThumbLX/32767.0f,ly=pad->sThumbLY/32767.0f;
 float rx=pad->sThumbRX/32767.0f,ry=pad->sThumbRY/32767.0f;
 if(fabsf(lx)<0.18f)lx=0; if(fabsf(ly)<0.18f)ly=0;
 if(fabsf(rx)<0.22f && fabsf(ry)<0.22f) { rx=0; ry=0; }
 float nx,ny;
 if(p->mode==0) {
  // Raycast mode: horizontal right-stick movement turns the player.
  p->angle=NormAngle(p->angle+rx*2.8f*dt);
  float slow=p->freeze?0.55f:1.0f;
  nx=p->x+(cosf(p->angle)*ly-sinf(p->angle)*lx)*3.2f*dt*p->moveMult*slow;
  ny=p->y+(sinf(p->angle)*ly+cosf(p->angle)*lx)*3.2f*dt*p->moveMult*slow;
 } else {
  // 2D mode movement remains aligned to the map, regardless of aim.
  if(rx!=0 || ry!=0)p->angle=atan2f(-ry,rx);
  float slow=p->freeze?0.55f:1.0f;
  nx=p->x+lx*3.2f*dt*p->moveMult*slow;
  ny=p->y-ly*3.2f*dt*p->moveMult*slow;
 }
 if(!HitWall(nx+((nx>p->x)?0.20f:-0.20f),p->y))p->x=nx;
 if(!HitWall(p->x,ny+((ny>p->y)?0.20f:-0.20f)))p->y=ny;
 if(TriggerDown(n))Shoot(n,now);
}
static void UpdateMines(DWORD now) {
 int i,n;
 for(i=0;i<24;i++)if(g_mines[i].active) {
  for(n=0;n<2;n++)if(n!=g_mines[i].owner && g_p[n].alive) {
   float dx=g_p[n].x-g_mines[i].x,dy=g_p[n].y-g_mines[i].y;
   float triggerRadius=g_p[g_mines[i].owner].explosive?0.95f:0.58f;
   if(sqrtf(dx*dx+dy*dy)<triggerRadius && (DWORD)(now-g_mines[i].born)>450) {
    int damage=g_mines[i].damage;
    if(g_p[g_mines[i].owner].explosive)damage=(int)(damage*1.8f);
    Damage(&g_p[n],damage,now);g_mines[i].active=0;break;
   }
  }
  if(g_mines[i].active && (DWORD)(now-g_mines[i].born)>18000)g_mines[i].active=0;
 }
}
static float AimAngle(Player* p,DWORD now) {
 if(p->wobblyAim)return NormAngle(p->angle+sinf((float)now*0.012f+(float)(p-&g_p[0])*2.3f)*0.523599f);
 return p->angle;
}
static void Draw2D(Player* p,int enemyIndex,float offset,float w,float h) {
 int x,y; float cell=((w<h-75.0f)?w:(h-75.0f))/MAP_H;
 float ox=offset+(w-MAP_W*cell)*0.5f,oy=38.0f;
 Rect(offset,0,w,h,0xff101923);
 for(y=0;y<MAP_H;y++)for(x=0;x<MAP_W;x++) {
  DWORD c=IsWall(x,y)?0xff596777:0xff202e39;
  Rect(ox+x*cell,oy+y*cell,cell-1,cell-1,c);
 }
 for(int m=0;m<24;m++)if(g_mines[m].active) {
  Rect(ox+g_mines[m].x*cell-cell*0.22f,oy+g_mines[m].y*cell-cell*0.22f,cell*0.44f,cell*0.44f,0xffffa52f);
  Rect(ox+g_mines[m].x*cell-cell*0.08f,oy+g_mines[m].y*cell-cell*0.08f,cell*0.16f,cell*0.16f,0xffffef8a);
 }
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
 for(int m=0;m<24;m++)if(g_mines[m].active) {
  float dx=g_mines[m].x-p->x,dy=g_mines[m].y-p->y;
  float d=sqrtf(dx*dx+dy*dy);
  float a=NormAngle(atan2f(dy,dx)-p->angle);
  if(d>0.15f && fabsf(a)<0.72f && d<RayDistance(p->x,p->y,atan2f(dy,dx),NULL)) {
   float sx=offset+w*0.5f+(a/1.12f)*w;
   float size=(h*0.20f)/d;if(size>h*0.18f)size=h*0.18f;
   Rect(sx-size*0.5f,horizon-size*0.5f,size,size,0xffffa52f);
  }
 }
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
 float crossX=offset+w*0.5f+NormAngle(AimAngle(p,GetTickCount())-p->angle)*w/1.12f;
 Rect(crossX-9,horizon-1,18,2,0xffffffff);
 Rect(crossX-1,horizon-9,2,18,0xffffffff);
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

static void DrawDraftPanel(Player* p,float offset,float w) {
 int i;
 DWORD accent=(p==&g_p[0])?0xff38bde8:0xffef9a45;
 Rect(offset+18,92,w-36,520,0xee101923);
 DrawString("CHOOSE AN UPGRADE",offset+36,108,3.0f,0xffffffff);
 for(i=0;i<3;i++) {
  int id=p->cardOptions[i]; float y=170+i*135;
  Rect(offset+30,y,w-60,112,i==p->cardChoice?accent:0xff344452);
  DrawString(g_cardNames[id],offset+48,y+14,3.0f,0xffffffff);
  DrawString(g_cardDesc[id],offset+48,y+58,1.65f,0xffe1e9ef);
 }
 DrawString("DPAD LEFT RIGHT SELECT A PICK",offset+34,590,2.0f,0xffe1e9ef);
}
static void DrawHealth(Player* p,float offset,float w) {
 Rect(offset+14,12,w-28,10,0xff343c45);
 float healthRatio=p->hp/(float)(p->maxHp>0?p->maxHp:100);
 if(healthRatio>1.0f)healthRatio=1.0f;
 Rect(offset+14,12,(w-28)*healthRatio,10,p->hp>35?0xff38c878:0xffe34c4c);
 Rect(offset+14,27,(w-28)*(p->ammo/(float)(WeaponMag(p->weapon)+p->magBonus)),5,0xffe5c15c);
 DrawString("PISTOL",offset+14,42,2.0f,0xffffffff);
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
 DrawString("STARTER LOADOUT",offset+65,105,3.0f,0xffd5e0e8);
 // Three weapon cards
 Rect(offset+60,170,w-120,100,accent);
 DrawString("STARTER PISTOL",offset+90,195,5.0f,0xffffffff);
 DrawString("5 SHOTS 20 DAMAGE EACH",offset+90,235,2.5f,0xffffffff);
 // Mode selector
 Rect(offset+60,405,(w-140)*0.5f,48,p->mode==0?accent:0xff344452);
 DrawString("RAYCAST",offset+80,421,3.0f,0xffffffff);
 Rect(offset+80+(w-140)*0.5f,405,(w-140)*0.5f,48,p->mode==1?accent:0xff344452);
 DrawString("2D",offset+100+(w-140)*0.5f,421,4.0f,0xffffffff);
 Rect(offset+60,500,w-120,18,p->ready?0xff39c978:0xff5b6670);
 DrawString(p->ready?"READY":"PRESS A TO READY",offset+65,540,3.0f,0xffffffff);
 DrawString("Y SWITCH VIEW",offset+65,575,2.0f,0xffaab8c5);
 DrawString("START WITH PISTOL",offset+65,595,2.0f,0xffaab8c5);
 DrawString("LS MOVE RS TURN RT FIRE B RELOAD",offset+65,625,2.0f,0xffaab8c5);
}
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
   if(g_menuChoice==0) { g_state=STATE_WEAPON_SELECT; g_p[0].ready=g_p[1].ready=0; }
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
  if(g_p[0].ready && g_p[1].ready) { StartNewRun(); g_state=STATE_MATCH; }
 } else if(g_state==STATE_MATCH) {
  if(Pressed(0,XINPUT_GAMEPAD_BACK)) { g_state=STATE_MAIN_MENU; g_p[0].ready=g_p[1].ready=0; }
  else { UpdatePlayer(0,now,dt); UpdatePlayer(1,now,dt); UpdateMines(now); }
 }
}
static void Render() {
 g_dev->Clear(0,NULL,D3DCLEAR_TARGET,0xff080d13,1.0f,0);
 if(SUCCEEDED(g_dev->BeginScene())) {
  Bind2DRenderer();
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
  hr=Init2DRenderer();
  if(FAILED(hr)) OutputDebugStringA("SplitFire360: renderer initialization failed\n");
 }
 if(FAILED(hr)) OutputDebugStringA("SplitFire360: Direct3D device initialization failed\n");
 return hr;
}
void __cdecl main() {
 if(FAILED(InitD3D()))return;
 InitGame();
 while(1) { UpdateGame(); Render(); }
}
