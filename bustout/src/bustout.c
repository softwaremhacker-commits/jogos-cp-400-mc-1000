#include <stdint.h>
#include <string.h>
#include <arch/z80.h>
#define MOVE_RIGHT 1
#define MOVE_LEFT 2
#define MOVE_UP 4
#define MOVE_DOWN 8
#define MOVE_FIRE 16
#define COL_GREEN 0
#define COL_YELLOW 1
#define COL_BLUE 2
#define COL_RED 3
static void plot(int,int,unsigned char);
static void rect_fast(int,int,int,int,unsigned char);
static void draw_text(int,int,const char*,unsigned char,int);
static void draw_text_c(int,const char*,unsigned char,int);
static void draw_num(int,int,unsigned int,int,unsigned char);
static int read_input(void);
static void frame_wait(void);
static int frame_dt(unsigned int*);
static void sfx_start(int);
static void sfx_tick(int);
static void sound_off(void);
static unsigned int rnd(void);
static int rnd_range(int);
static int clampi(int,int,int);
static int absi(int);
static void mirror_score(void);
static void panel(int,int,int,int);
static void title_wait(void);
static void game_over_wait(void);
extern unsigned int score;
extern unsigned int hi_score;
extern int frame_no;
extern volatile unsigned int ticks;
extern int control_joystick_mode;
/* BUSTOUT MC-1000 - conversao homebrew CP 400 Color/CoCo -> MC-1000.
   Referencia de regras: Super Bustout (Tandy 26-3056, 1981,
   cartucho de 4 KB para maquina de 16 KB): quebrar tres paredes
   de blocos com bola e raquete, no modo com GRAVIDADE - a bola e
   puxada para baixo e a raquete tambem sobe/desce para encontra-la
   e bater forte. Implementacao original: nenhum codigo, desenho
   ou som copiado, nenhuma ROM baixada. Sequencia 01 do conjunto
   "CP 400 - MC 1000". Credito: Dr. Marcelo Coelho Silva, OAB-ES 28266.
   Video CG6 128x192 (mesmo MC6847 do CP 400), CSS=0. */
#define HUD_H 14
#define WALL_L 4
#define WALL_R 124
#define WALL_T 18
#define COLS 10
#define ROWS 6
#define BRICK_W 11
#define BRICK_H 5
#define BRICK_X0 4
#define BRICK_Y0 26
#define PADDLE_W 20
#define PADDLE_H 4
#define BALL_S 3
int paddle_x, paddle_y;
int ball_x, ball_y, ball_vx, ball_vy, ball_state;
int lives, wall_no, level, bricks_left, bricks_broken, paddle_hits;
static int ball_fx, ball_fy, grav_acc, serve_count;
static unsigned char brick_hp[ROWS*COLS];
static const unsigned char row_color[ROWS]={3,1,0,3,1,0};
static const unsigned char row_points[ROWS]={60,50,40,30,20,10};
static int brick_px(int c){ return BRICK_X0+c*(BRICK_W+1); }
static int brick_py(int r){ return BRICK_Y0+r*(BRICK_H+1); }
static int hud_score=-1,hud_lives=-1,hud_wall=-1;
static void draw_hud(int force){
    if(force){ rect_fast(0,0,128,HUD_H,COL_BLUE);
        rect_fast(0,HUD_H-1,128,1,COL_GREEN);
        draw_text(2,4,"PONTOS",COL_GREEN,1);
        draw_text(62,4,"BOLAS",COL_GREEN,1);
        draw_text(96,4,"PAREDE",COL_GREEN,1);
        hud_score=hud_lives=hud_wall=-1; }
    if((int)score!=hud_score){ hud_score=(int)score;
        rect_fast(28,4,20,5,COL_BLUE); draw_num(28,4,score,5,COL_YELLOW);
        mirror_score(); }
    if(lives!=hud_lives){ hud_lives=lives;
        rect_fast(84,4,8,5,COL_BLUE);
        draw_num(84,4,(unsigned int)(lives<0?0:lives),2,COL_YELLOW); }
    if(wall_no!=hud_wall){ hud_wall=wall_no;
        rect_fast(120,4,8,5,COL_BLUE);
        draw_num(120,4,(unsigned int)wall_no,2,COL_YELLOW); }
}
static void draw_brick(int r,int c){
    int x=brick_px(c),y=brick_py(r);
    if(!brick_hp[r*COLS+c]){ rect_fast(x,y,BRICK_W,BRICK_H,COL_BLUE); return; }
    rect_fast(x,y,BRICK_W,BRICK_H,row_color[r]);
    rect_fast(x,y,BRICK_W,1,COL_YELLOW);
    if(brick_hp[r*COLS+c]>=2) rect_fast(x+1,y+2,BRICK_W-2,1,COL_BLUE);
}
static void draw_walls(void){
    rect_fast(0,HUD_H,128,192-HUD_H,COL_BLUE);
    rect_fast(0,HUD_H,WALL_L,192-HUD_H,COL_GREEN);
    rect_fast(WALL_R,HUD_H,128-WALL_R,192-HUD_H,COL_GREEN);
    rect_fast(0,HUD_H,128,WALL_T-HUD_H,COL_GREEN);
    rect_fast(0,188,128,4,COL_RED);
}
static void setup_wall(void){
    int r,c; bricks_left=0;
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++){
        unsigned char hp=1;
        if(wall_no>=2&&r==0) hp=2;
        if(wall_no>=3&&r==1) hp=2;
        brick_hp[r*COLS+c]=hp; bricks_left++;
    }
    draw_walls();
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) draw_brick(r,c);
    draw_hud(1);
}
static void draw_paddle(void){
    rect_fast(paddle_x,paddle_y,PADDLE_W,PADDLE_H,COL_GREEN);
    rect_fast(paddle_x,paddle_y,PADDLE_W,1,COL_YELLOW);
}
static void erase_paddle_at(int x,int y){
    rect_fast(x,y,PADDLE_W,PADDLE_H,COL_BLUE);
}
static void draw_ball(void){
    rect_fast(ball_x,ball_y,BALL_S,BALL_S,COL_YELLOW);
    plot(ball_x+1,ball_y+1,COL_RED);
}
static void erase_ball_at(int x,int y){
    int r,c;
    rect_fast(x,y,BALL_S,BALL_S,COL_BLUE);
    if(y+BALL_S>BRICK_Y0&&y<brick_py(ROWS-1)+BRICK_H)
        for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++){
            int bx=brick_px(c),by=brick_py(r);
            if(brick_hp[r*COLS+c]&&x<bx+BRICK_W&&x+BALL_S>bx&&
               y<by+BRICK_H&&y+BALL_S>by) draw_brick(r,c);
        }
    if(x<WALL_L) rect_fast(0,y,WALL_L,BALL_S,COL_GREEN);
    if(x+BALL_S>WALL_R) rect_fast(WALL_R,y,128-WALL_R,BALL_S,COL_GREEN);
    if(y<WALL_T) rect_fast(x,HUD_H,BALL_S,WALL_T-HUD_H,COL_GREEN);
}
static void serve_ball(void){
    ball_state=0; ball_vx=0; ball_vy=0; ball_fx=0; ball_fy=0;
    paddle_x=54; paddle_y=172;
    ball_x=paddle_x+PADDLE_W/2-1; ball_y=paddle_y-BALL_S;
}
static int brick_under_ball(void){
    int r,c;
    if(ball_y+BALL_S<=BRICK_Y0||ball_y>=brick_py(ROWS-1)+BRICK_H) return -1;
    for(r=0;r<ROWS;r++){ int by=brick_py(r);
        if(ball_y+BALL_S<=by||ball_y>=by+BRICK_H) continue;
        for(c=0;c<COLS;c++){ int bx=brick_px(c);
            if(brick_hp[r*COLS+c]&&ball_x<bx+BRICK_W&&ball_x+BALL_S>bx)
                return r*COLS+c;
        } }
    return -1;
}
static int hit_brick(int r,int c){
    unsigned char *hp=&brick_hp[r*COLS+c];
    if(*hp>=2){ (*hp)--; draw_brick(r,c); score+=5; sfx_start(3); return 0; }
    *hp=0; draw_brick(r,c); bricks_left--; bricks_broken++;
    score+=(unsigned int)row_points[r]; sfx_start(3);
    return bricks_left<=0;
}
/* devolve 0 segue, 1 perdeu, 2 parede limpa. Gravidade: vy cresce
   para baixo; bater subindo com a raquete da o impulso forte. */
static int paddle_vy;
static int step_ball(void){
    int cell;
    if(ball_state==0){
        ball_x=paddle_x+PADDLE_W/2-1; ball_y=paddle_y-BALL_S; return 0;
    }
    grav_acc++;
    if(grav_acc>=2){ grav_acc=0; if(ball_vy<30) ball_vy+=1; }
    ball_fx+=ball_vx; ball_fy+=ball_vy;
    while(ball_fx>=8||ball_fx<=-8){
        int dir=ball_fx>=8?1:-1;
        ball_fx-=dir*8; ball_x+=dir;
        if(ball_x<WALL_L){ ball_x=WALL_L; ball_vx=-ball_vx; ball_fx=0;
            sfx_start(2); break; }
        if(ball_x+BALL_S>WALL_R){ ball_x=WALL_R-BALL_S; ball_vx=-ball_vx;
            ball_fx=0; sfx_start(2); break; }
        cell=brick_under_ball();
        if(cell>=0){ ball_x-=dir; ball_vx=-ball_vx; ball_fx=0;
            if(hit_brick(cell/COLS,cell%COLS)) return 2;
            break; }
    }
    while(ball_fy>=8||ball_fy<=-8){
        int dir=ball_fy>=8?1:-1;
        ball_fy-=dir*8; ball_y+=dir;
        if(ball_y<WALL_T){ ball_y=WALL_T; if(ball_vy<0)ball_vy=-ball_vy/2;
            ball_fy=0; sfx_start(2); break; }
        if(dir>0&&ball_y+BALL_S>=paddle_y&&ball_y<paddle_y+PADDLE_H&&
           ball_x+BALL_S>paddle_x&&ball_x<paddle_x+PADDLE_W){
            int center=paddle_x+PADDLE_W/2;
            int zone=(ball_x+1-center)*8/PADDLE_W;
            zone=clampi(zone,-4,4);
            ball_vx=zone*4;
            ball_vy=-24-(paddle_vy<0?10:0)-level*2;
            if(ball_vy<-34) ball_vy=-34;
            ball_y=paddle_y-BALL_S; ball_fy=0; paddle_hits++;
            sfx_start(1); break;
        }
        cell=brick_under_ball();
        if(cell>=0){ ball_y-=dir; ball_vy=-ball_vy; ball_fy=0;
            if(hit_brick(cell/COLS,cell%COLS)) return 2;
            break; }
        if(ball_y>188) return 1;
    }
    return 0;
}
static void move_paddle(int input){
    int ox=paddle_x, oy=paddle_y;
    paddle_vy=0;
    if(input&MOVE_LEFT) paddle_x-=3;
    if(input&MOVE_RIGHT) paddle_x+=3;
    if(input&MOVE_UP){ paddle_y-=2; paddle_vy=-2; }
    if(input&MOVE_DOWN){ paddle_y+=2; paddle_vy=2; }
    paddle_x=clampi(paddle_x,WALL_L,WALL_R-PADDLE_W);
    paddle_y=clampi(paddle_y,120,184);
    if(paddle_x!=ox||paddle_y!=oy){ erase_paddle_at(ox,oy); draw_paddle(); }
}
static void pause_sfx(int frames){
    int i; for(i=0;i<frames;i++){ sfx_tick(1); frame_wait(); frame_no++; }
    sound_off();
}
static void play_game(void){
    int prev=0xFFFF; unsigned int last=ticks;
    score=0; lives=5; wall_no=1; level=1;
    bricks_broken=0; paddle_hits=0; serve_count=0;
    setup_wall(); serve_ball(); draw_paddle(); draw_ball();
    while(lives>0){
        int input,dt,step,result=0,obx=ball_x,oby=ball_y;
        dt=frame_dt(&last); frame_no++;
        input=read_input(); move_paddle(input);
        if(ball_state==0&&(input&MOVE_FIRE)&&!(prev&MOVE_FIRE)){
            ball_state=1; serve_count++;
            ball_vx=(serve_count&1)?6:-6; ball_vy=-26-level*2;
            sfx_start(1);
        }
        prev=input;
        for(step=0;step<dt&&result==0;step++) result=step_ball();
        if(ball_x!=obx||ball_y!=oby){ erase_ball_at(obx,oby); draw_ball(); }
        if(ball_y+BALL_S>=paddle_y-2&&ball_y<paddle_y+PADDLE_H+2) draw_paddle();
        draw_hud(0); sfx_tick(dt);
        if(result==2){
            score+=250; sfx_start(5); pause_sfx(44);
            wall_no++;
            if(wall_no>3){ wall_no=1; level++; lives++; }
            setup_wall(); serve_ball(); draw_paddle(); draw_ball();
            prev=0xFFFF; last=ticks; continue;
        }
        if(result==1){
            lives--; draw_hud(0); sfx_start(4); pause_sfx(30);
            if(lives<=0) return;
            { int r,c; draw_walls();
              for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++)
                  if(brick_hp[r*COLS+c]) draw_brick(r,c);
              draw_hud(1); }
            serve_ball(); draw_paddle(); draw_ball();
            prev=0xFFFF; last=ticks; continue;
        }
        frame_wait();
    }
}
static void title_screen(void){
    int r,c;
    score=0; lives=5; wall_no=1; level=1;
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) brick_hp[r*COLS+c]=1;
    bricks_left=ROWS*COLS;
    draw_walls();
    for(r=0;r<ROWS;r++) for(c=0;c<COLS;c++) draw_brick(r,c);
    draw_hud(1);
    rect_fast(14,74,100,30,COL_BLUE);
    draw_text_c(78,"BUSTOUT",COL_RED,3);
    draw_text_c(76,"BUSTOUT",COL_YELLOW,3);
    draw_text_c(94,"CP400 - MC-1000",COL_GREEN,1);
    paddle_x=54; paddle_y=172; ball_x=62; ball_y=130;
    draw_ball(); draw_paddle();
    draw_text_c(116,"QUEBRE AS 3 PAREDES",COL_YELLOW,1);
    draw_text_c(128,"A GRAVIDADE PUXA A BOLA",COL_GREEN,1);
    draw_text_c(140,"O P MOVE  Q A SOBE DESCE",COL_GREEN,1);
    draw_text_c(152,"SUBA BATENDO P FICAR FORTE",COL_GREEN,1);
    draw_text_c(166,"MARCELO COELHO SILVA",COL_YELLOW,1);
    title_wait();
}
static void game_over_screen(void){
    panel(14,58,100,78);
    draw_text_c(68,"FIM DE JOGO",COL_RED,2);
    draw_text_c(66,"FIM DE JOGO",COL_YELLOW,2);
    draw_text(30,90,"PONTOS",COL_GREEN,1); draw_num(58,90,score,5,COL_YELLOW);
    draw_text(30,100,"PAREDE",COL_GREEN,1);
    draw_num(58,100,(unsigned int)wall_no,2,COL_YELLOW);
    draw_text(30,110,"RECORDE",COL_GREEN,1); draw_num(58,110,hi_score,5,COL_YELLOW);
    draw_text_c(124,"FOGO VOLTA",COL_GREEN,1);
    game_over_wait();
}
#asm
_plot:
    push ix
    ld ix,0
    add ix,sp
    ld a,(ix+4)         ; cor
    and 3
    ld (plot_c),a
    ld l,(ix+6)         ; y
    ld h,(ix+7)
    ld (plot_y),hl
    ld l,(ix+8)         ; x
    ld h,(ix+9)
    ld (plot_x),hl
    pop ix
plot_core:
    ld hl,(plot_x)
    ld a,h
    or a
    ret nz
    ld a,l
    cp 128
    ret nc
    ld hl,(plot_y)
    ld a,h
    or a
    ret nz
    ld a,l
    cp 192
    ret nc
    ; p = $8000 + y*32 + x/4
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$8000
    add hl,de
    ld a,(plot_x)
    srl a
    srl a
    ld e,a
    ld d,0
    add hl,de
    ; shift = 6 - (x&3)*2 ; mascara = 3<<shift ; padrao = cor<<shift
    ld a,(plot_x)
    and 3
    add a,a
    ld b,a
    ld a,6
    sub b
    ld b,a
    ld a,3
    ld c,a
    ld a,(plot_c)
    inc b
plot_shift:
    dec b
    jr z,plot_done
    sla c
    sla a
    jr plot_shift
plot_done:
    ld b,a              ; padrao
    ld a,c
    cpl
    and (hl)
    or b
    ld (hl),a
    ret
plot_x: dw 0
plot_y: dw 0
plot_c: db 0

rect_set_pat:
    and 3
    ld b,a
    rlca
    rlca
    or b
    rlca
    rlca
    or b
    rlca
    rlca
    or b
    ld (rect_pat),a
    ret

; span_small: retangulo pequeno com y/h ja validos; recorta so x.
; Entrada: span_x (dw, com sinal), span_y/w/h (db), rect_pat.
span_small:
    ld hl,(span_x)
    bit 7,h
    jr z,span_xok
    ld a,(span_w)
    ld e,a
    ld d,0
    add hl,de
    bit 7,h
    ret nz
    ld a,h
    or l
    ret z
    ld a,l
    ld (span_w),a
    ld hl,0
    ld (span_x),hl
span_xok:
    ld a,(span_x)
    cp 128
    ret nc
    ld b,a
    ld a,(span_w)
    or a
    ret z
    add a,b
    cp 129
    jr c,span_wok
    ld a,128
    sub b
    ld (span_w),a
span_wok:
    ld a,(span_x)
    ld b,a
    ld a,(span_w)
    add a,b
    dec a
    ld (span_x2),a
    ld a,b
    srl a
    srl a
    ld (span_bx),a
    ld a,(span_x2)
    srl a
    srl a
    ld c,a
    ld a,(span_bx)
    ld b,a
    ld a,c
    sub b
    ld (span_n),a
    ld a,(span_x)
    and 3
    ld e,a
    ld d,0
    ld hl,span_m1tab
    add hl,de
    ld a,(hl)
    ld (rect_m1v),a
    ld a,(span_x2)
    and 3
    ld e,a
    ld d,0
    ld hl,span_m2tab
    add hl,de
    ld a,(hl)
    ld (rect_m2v),a
    ld a,(rect_m1v)
    ld b,a
    cpl
    ld (rect_nm1),a
    ld a,(rect_pat)
    and b
    ld (rect_pat1),a
    ld a,(rect_m2v)
    ld b,a
    cpl
    ld (rect_nm2),a
    ld a,(rect_pat)
    and b
    ld (rect_pat2),a
    ld a,(rect_m1v)
    ld b,a
    ld a,(rect_m2v)
    and b
    ld b,a
    cpl
    ld (rect_nm),a
    ld a,(rect_pat)
    and b
    ld (rect_patm),a
    ld a,(span_y)
    ld l,a
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$8000
    add hl,de
    ld a,(span_bx)
    ld e,a
    ld d,0
    add hl,de
    ld a,(span_h)
    ld (span_rows),a
span_row:
    push hl
    ld a,(span_n)
    or a
    jr z,span_single
    ld a,(rect_nm1)
    and (hl)
    ld b,a
    ld a,(rect_pat1)
    or b
    ld (hl),a
    inc hl
    ld a,(span_n)
    dec a
    jr z,span_last
    ld b,a
    ld a,(rect_pat)
span_mid:
    ld (hl),a
    inc hl
    djnz span_mid
span_last:
    ld a,(rect_nm2)
    and (hl)
    ld b,a
    ld a,(rect_pat2)
    or b
    ld (hl),a
    jr span_next
span_single:
    ld a,(rect_nm)
    and (hl)
    ld b,a
    ld a,(rect_patm)
    or b
    ld (hl),a
span_next:
    pop hl
    ld de,32
    add hl,de
    ld a,(span_rows)
    dec a
    ld (span_rows),a
    jr nz,span_row
    ret
rect_pat: db 0
rect_pat1: db 0
rect_pat2: db 0
rect_patm: db 0
rect_m1v: db 0
rect_m2v: db 0
rect_nm1: db 0
rect_nm2: db 0
rect_nm: db 0
span_m1tab: db $FF,$3F,$0F,$03
span_m2tab: db $C0,$F0,$FC,$FF
span_x: dw 0
span_y: db 0
span_w: db 0
span_h: db 0
span_bx: db 0
span_x2: db 0
span_n: db 0
span_rows: db 0

_rect_fast:
    push ix
    ld ix,0
    add ix,sp
    ld a,(ix+4)
    call rect_set_pat
    ld a,(ix+6)
    ld (span_h),a
    ld a,(ix+8)
    ld (span_w),a
    ld a,(ix+10)
    ld (span_y),a
    ld l,(ix+12)
    ld h,(ix+13)
    ld (span_x),hl
    pop ix
    jp span_small
#endasm

/* ---------------- fonte 3x5 original ---------------- */

struct glyph { char ch; unsigned char rows[5]; };
static const struct glyph font[] = {
    {' ', {0,0,0,0,0}},
    {'0', {7,5,5,5,7}}, {'1', {2,6,2,2,7}}, {'2', {7,1,7,4,7}},
    {'3', {7,1,3,1,7}}, {'4', {5,5,7,1,1}}, {'5', {7,4,7,1,7}},
    {'6', {7,4,7,5,7}}, {'7', {7,1,2,2,2}}, {'8', {7,5,7,5,7}},
    {'9', {7,5,7,1,7}},
    {'A', {2,5,7,5,5}}, {'B', {6,5,6,5,6}}, {'C', {3,4,4,4,3}},
    {'D', {6,5,5,5,6}}, {'E', {7,4,6,4,7}}, {'F', {7,4,6,4,4}},
    {'G', {3,4,5,5,3}}, {'H', {5,5,7,5,5}}, {'I', {7,2,2,2,7}},
    {'J', {7,1,1,5,2}}, {'K', {5,5,6,5,5}}, {'L', {4,4,4,4,7}},
    {'M', {5,7,7,5,5}}, {'N', {5,7,7,7,5}}, {'O', {2,5,5,5,2}},
    {'P', {6,5,6,4,4}}, {'Q', {2,5,5,6,3}}, {'R', {6,5,6,5,5}},
    {'S', {3,4,2,1,6}}, {'T', {7,2,2,2,2}}, {'U', {5,5,5,5,7}},
    {'V', {5,5,5,5,2}}, {'W', {5,5,7,7,5}}, {'X', {5,5,2,5,5}},
    {'Y', {5,5,2,2,2}}, {'Z', {7,1,2,4,7}},
    {'-', {0,0,7,0,0}}, {'!', {2,2,2,0,2}}, {':', {0,2,0,2,0}},
    {'.', {0,0,0,0,2}}, {'/', {1,1,2,4,4}},
    {0, {0,0,0,0,0}}
};

static void draw_text(int x, int y, const char *s, unsigned char c,
                      int scale)
{
    int r, col;
    const struct glyph *g;
    for (; *s; s++) {
        g = font;
        while (g->ch && g->ch != *s) g++;
        for (r = 0; r < 5; r++)
            for (col = 0; col < 3; col++)
                if (g->rows[r] & (4 >> col)) {
                    if (scale == 1)
                        plot(x + col, y + r, c);
                    else
                        rect_fast(x + col * scale, y + r * scale,
                                  scale, scale, c);
                }
        x += 4 * scale;
    }
}

static int text_w(const char *s, int scale)
{
    return (int)strlen(s) * 4 * scale - scale;
}

static void draw_text_c(int y, const char *s, unsigned char c,
                        int scale)
{
    draw_text((128 - text_w(s, scale)) / 2, y, s, c, scale);
}

static void draw_num(int x, int y, unsigned int value, int digits,
                     unsigned char c)
{
    char buf[6];
    int i;
    for (i = digits - 1; i >= 0; i--) {
        buf[i] = (char)('0' + value % 10);
        value /= 10;
    }
    buf[digits] = 0;
    draw_text(x, y, buf, c, 1);
}


/* entrada: matriz direta pelo AY, reg7 reescrito a cada varredura.
   Y1(0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
             1/joy-dir=10 9/fogo=20 ; Y0: P=04 Y7: O=02
   Y5: M=02 Y4: espaco=08. Q e o ponto eletrico do "baixo" do
   joystick: no modo teclado vale subir, no joystick descer. */
#define AY_MIXER 0x5C
static unsigned char scan_line(unsigned char latch){
    z80_outp(0x20,7); z80_outp(0x60,AY_MIXER);
    z80_outp(0x20,14); z80_outp(0x60,latch);
    z80_outp(0x20,15);
    return (unsigned char)~z80_inp(0x40);
}
int control_joystick_mode;
static int input_fire_joy, input_fire_key;
static int read_input(void){
    int input=0; unsigned char y1=scan_line(0xFD);
    if(y1&0x02) input|=MOVE_UP;
    if(y1&0x04) input|=(control_joystick_mode?MOVE_DOWN:MOVE_UP);
    if(y1&0x01) input|=MOVE_DOWN;
    if(y1&0x08) input|=MOVE_LEFT;
    if(y1&0x10) input|=MOVE_RIGHT;
    input_fire_joy=0;
    if(y1&0x20){ input_fire_joy=1; input|=MOVE_FIRE; }
    { static const unsigned char keys[4][3]={
        {0x7F,0x02,MOVE_LEFT},{0xFE,0x04,MOVE_RIGHT},
        {0xDF,0x02,MOVE_FIRE},{0xEF,0x08,MOVE_FIRE}};
      int i; input_fire_key=0;
      for(i=0;i<4;i++) if(scan_line(keys[i][0])&keys[i][1]){
          input|=keys[i][2];
          if(keys[i][2]==MOVE_FIRE) input_fire_key=1;
      } }
    return input;
}
/* IRQ propria de 368 Hz, sem encadear a da ROM */
volatile unsigned int ticks;
static unsigned int next_frame;
extern void tick_isr(void);
#asm
_tick_isr:
    push hl
    ld hl,(_ticks)
    inc hl
    ld (_ticks),hl
    pop hl
    ei
    reti
#endasm
static void frame_wait(void){
    unsigned int guard=0;
    next_frame+=12;
    if((int)(ticks-next_frame)>12) next_frame=ticks;
    while((int)(ticks-next_frame)<0){
        if(++guard>20000U){ next_frame=ticks; break; }
    }
}
static int frame_dt(unsigned int *last){
    unsigned int now=ticks; int dt=(int)((now-*last)/12U);
    *last=now; if(dt<1)dt=1; if(dt>3)dt=3; return dt;
}
/* som AY original: canal A tom, canal C ruido */
static int sfx_frames, sfx_kind;
static void ay_write(unsigned char r,unsigned char v){
    z80_outp(0x20,r); z80_outp(0x60,v);
}
static void ay_tone(int ch,int period,int vol){
    ay_write((unsigned char)(ch*2),(unsigned char)(period&0xFF));
    ay_write((unsigned char)(ch*2+1),(unsigned char)((period>>8)&0x0F));
    ay_write((unsigned char)(8+ch),(unsigned char)vol);
}
static void ay_init(void){
    ay_write(7,AY_MIXER); ay_tone(0,0,0); ay_tone(1,0,0);
    ay_tone(2,0,0); ay_write(6,16); sfx_frames=0;
}
static void sound_off(void){ ay_tone(0,0,0); ay_write(10,0); sfx_frames=0; }
static const int sfx_period[9]={0,220,330,140,90,255,180,110,60};
static const int sfx_len[9]={0,4,4,5,30,44,30,16,24};
static void sfx_start(int kind){ sfx_kind=kind; sfx_frames=sfx_len[kind]; }
static void sfx_tick(int dt){
    int p;
    if(sfx_frames<=0) return;
    sfx_frames-=dt;
    if(sfx_frames<=0){ sound_off(); return; }
    p=sfx_period[sfx_kind];
    if(sfx_kind==4) p+=(30-sfx_frames)*14;
    if(sfx_kind==5) p-=((44-sfx_frames)/11)*40;
    if(sfx_kind==6) p-=((30-sfx_frames)/10)*36;
    if(sfx_kind==8) p+=(24-sfx_frames)*8;
    if(p<28)p=28;
    ay_tone(0,p,11);
    if(sfx_kind==4||sfx_kind==8){ ay_write(6,10); ay_write(10,7); }
    else ay_write(10,0);
}
/* aleatorio simples (LFSR), semeado pelos ticks no titulo */
static unsigned int rng_state=0xACE1;
static unsigned int rnd(void){
    unsigned int x=rng_state;
    x^=x<<7; x^=x>>9; x^=x<<8; rng_state=x; return x;
}
static int rnd_range(int n){ return (int)(rnd()%(unsigned int)n); }
static int clampi(int v,int lo,int hi){ if(v<lo)return lo; if(v>hi)return hi; return v; }
static int absi(int v){ return v<0?-v:v; }
unsigned int score;
unsigned int hi_score;
int frame_no;
static void mirror_score(void){
    unsigned int a=score/10, b=hi_score/10;
    *(volatile unsigned char*)0x0123=(unsigned char)(a>255?255:a);
    *(volatile unsigned char*)0x0124=(unsigned char)(b>255?255:b);
}
static void panel(int x,int y,int w,int h){
    rect_fast(x,y,w,h,COL_GREEN);
    rect_fast(x+2,y+2,w-4,h-4,COL_BLUE);
}
static void title_wait(void){
    int input,prev=0xFFFF;
    for(;;){
        input=read_input();
        if((input&MOVE_FIRE)&&!(prev&MOVE_FIRE)){
            control_joystick_mode=0;
            if(input_fire_joy&&!input_fire_key) control_joystick_mode=1;
            rng_state^=ticks|1;
            return;
        }
        prev=input; frame_wait(); frame_no++;
        if((frame_no&15)==0){
            rect_fast(8,182,112,7,COL_BLUE);
            if((frame_no>>4)&1)
                draw_text_c(183,"M TECLADO - FOGO JOYSTICK",COL_YELLOW,1);
            else if(hi_score>0){
                draw_text(30,183,"RECORDE",COL_GREEN,1);
                draw_num(62,183,hi_score,5,COL_YELLOW);
            }
        }
    }
}
static void game_over_wait(void){
    int input,prev=0xFFFF;
    for(;;){
        input=read_input();
        if((input&MOVE_FIRE)&&!(prev&MOVE_FIRE)) return;
        prev=input; frame_wait(); frame_no++;
    }
}
#define MC_PLAY ((volatile unsigned char*)0x0104)
#define MC_PLAYMX ((volatile unsigned char*)0x0105)
#define MC_HEAD ((volatile unsigned char*)0x0106)
#define MC_RCRDPT ((volatile unsigned int*)0x0109)
#define MC_RECORD ((volatile unsigned char*)0x010B)
#define MC_KEY0 ((volatile unsigned char*)0x011B)
#define MC_JOB ((volatile unsigned char*)0x0120)
#define MC_SCOREA ((volatile unsigned char*)0x0123)
#define MC_SCOREB ((volatile unsigned char*)0x0124)
#define MC_SHAPE0 ((volatile unsigned char*)0x0125)
#define MC_JOBM ((volatile unsigned char*)0x0130)
#define MC_DSNAM ((volatile unsigned int*)0x0163)
#define MC_DENAM ((volatile unsigned int*)0x0165)
static void gaming_mode_init(void){
    int i; volatile unsigned char*page=(volatile unsigned char*)0x0100;
    for(i=0;i<256;i++) page[i]=0xFF;
    *MC_PLAY=0x01; *MC_PLAYMX=0x01; *MC_HEAD=0x00;
    *MC_RCRDPT=0x010B;
    for(i=0;i<16;i++) MC_RECORD[i]=0;
    for(i=0;i<4;i++) MC_KEY0[i]=0xFF;
    *MC_JOB=0xC9; *MC_SCOREA=0; *MC_SCOREB=0;
    *MC_SHAPE0=0xFF; *MC_JOBM=0xC9;
    page[0x39]=0; page[0x42]=0; page[0x4B]=0; page[0x5E]=0;
    *MC_DSNAM=0x8000; *MC_DENAM=0x8200;
}
static void title_screen(void);
static void play_game(void);
static void game_over_screen(void);
int main(void){
    hi_score=0; score=0;
    __asm__("\tdi\n");
    gaming_mode_init();
    z80_outp(0x80,0x98); /* MC6847 CG6 CSS=0: verde/amarelo/azul/vermelho */
    ay_init();
    *(unsigned char*)0x0038=0xC3;
    *(unsigned int*)0x0039=(unsigned int)tick_isr;
    ticks=0; next_frame=0;
    __asm__("\tei\n");
    for(;;){
        title_screen();
        play_game();
        if(score>hi_score) hi_score=score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
