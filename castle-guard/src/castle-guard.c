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
/* CASTLE GUARD MC-1000 - conversao homebrew CP 400/CoCo -> MC-1000.
   Referencia: Castle Guard (Tandy 26-3079, 1981/82, cartucho 4 KB,
   16 KB RAM): defender o castelo com a lanca magica de Merlin,
   rebatendo a bola de fogo para o castelo adversario; cada acerto
   faz o castelo afundar, lagos freiam a bola, vence quem derruba o
   castelo rival. Aqui 1 jogador contra o computador (o original
   tambem tinha 2 jogadores e demo). Implementacao original, sem
   ROM/codigo/arte copiados. Sequencia 01 "CP 400 - MC 1000".
   Credito: Dr. Marcelo Coelho Silva, OAB-ES 28266. CG6 CSS=0. */
#define HUD_H 14
#define FIELD_T 18
#define FIELD_B 188
#define CASTLE_W 16
#define MAX_SINK 10
int pike_x, pike_y;          /* lanca do jogador */
int cpu_x, cpu_y;
int ball_x, ball_y, ball_vx, ball_vy;
int player_sink, cpu_sink;    /* 0..10 afundamento */
int rounds_won, round_no, hits_dealt, hits_taken, ball_in_lake;
static int ball_fx, ball_fy, serve_timer, cpu_err, cpu_err_t;
static int hud_score=-1,hud_round=-1;
static void draw_hud(int force){
    if(force){ rect_fast(0,0,128,HUD_H,COL_BLUE);
        rect_fast(0,HUD_H-1,128,1,COL_GREEN);
        draw_text(2,4,"PONTOS",COL_GREEN,1);
        draw_text(58,4,"RODADA",COL_GREEN,1);
        draw_text(96,4,"VENCEU",COL_GREEN,1);
        hud_score=hud_round=-1; }
    if((int)score!=hud_score){ hud_score=(int)score;
        rect_fast(28,4,20,5,COL_BLUE); draw_num(28,4,score,5,COL_YELLOW);
        mirror_score(); }
    if(round_no!=hud_round){ hud_round=round_no;
        rect_fast(84,4,8,5,COL_BLUE);
        draw_num(84,4,(unsigned int)round_no,2,COL_YELLOW);
        rect_fast(120,4,8,5,COL_BLUE);
        draw_num(120,4,(unsigned int)rounds_won,2,COL_YELLOW); }
}
/* castelo: torre com ameias; afunda sink*3 px no chao */
static void draw_castle(int side){
    int x=side?128-CASTLE_W:0;
    int sink=side?cpu_sink:player_sink;
    int top=70+sink*3, h=FIELD_B-top;
    unsigned char body=side?COL_RED:COL_GREEN;
    rect_fast(x,FIELD_T,CASTLE_W,FIELD_B-FIELD_T,COL_GREEN);
    if(h<=0) return;
    rect_fast(x,top,CASTLE_W,h,body);
    rect_fast(x,top,4,8,body); rect_fast(x+6,top,4,8,body);
    rect_fast(x+12,top,4,8,body);
    rect_fast(x+2,top+8,CASTLE_W-4,2,COL_YELLOW);
    /* porta e janela */
    rect_fast(x+5,FIELD_B-16,6,16,COL_BLUE);
    rect_fast(x+6,top+16,4,6,COL_YELLOW);
    if(sink>0) rect_fast(x,FIELD_B-sink*3,CASTLE_W,2,COL_YELLOW);
}
static void draw_lakes(void){
    /* dois lagos azuis sobre fundo verde do campo */
    rect_fast(44,52,16,10,COL_BLUE); rect_fast(48,49,8,16,COL_BLUE);
    rect_fast(68,132,16,10,COL_BLUE); rect_fast(72,129,8,16,COL_BLUE);
    plot(50,56,COL_YELLOW); plot(76,136,COL_YELLOW);
}
static void draw_field(void){
    rect_fast(0,HUD_H,128,192-HUD_H,COL_GREEN);
    rect_fast(0,HUD_H,128,FIELD_T-HUD_H,COL_GREEN);
    rect_fast(62,FIELD_T,4,FIELD_B-FIELD_T,COL_YELLOW);
    rect_fast(0,FIELD_B,128,4,COL_RED);
    draw_lakes();
    draw_castle(0); draw_castle(1);
    draw_hud(1);
}
static int in_lake(int x,int y){
    if(x>=44&&x<60&&y>=49&&y<65) return 1;
    if(x>=68&&x<84&&y>=129&&y<145) return 1;
    return 0;
}
static void draw_pike(int x,int y,unsigned char c){
    rect_fast(x,y,3,14,c);
    plot(x+1,y-2,COL_YELLOW); plot(x+1,y-1,COL_YELLOW);
    rect_fast(x-2,y+12,7,2,c);
}
static void erase_pike(int x,int y){
    /* fundo: verde, faixa central amarela ou lago azul */
    int yy;
    for(yy=y-2;yy<y+14;yy++){
        unsigned char c=COL_GREEN;
        if(in_lake(x,yy)) c=COL_BLUE;
        rect_fast(x-2,yy,7,1,c);
        if(x-2<66&&x+5>62&&yy>=FIELD_T&&yy<FIELD_B)
            rect_fast(62,yy,4,1,COL_YELLOW);
    }
    draw_lakes();
}
static void draw_ball(void){
    rect_fast(ball_x,ball_y,4,4,COL_YELLOW);
    plot(ball_x+1,ball_y+1,COL_RED); plot(ball_x+2,ball_y+2,COL_RED);
}
static void erase_ball_at(int x,int y){
    int yy;
    for(yy=y;yy<y+4;yy++){
        unsigned char c=COL_GREEN;
        if(in_lake(x+2,yy)) c=COL_BLUE;
        rect_fast(x,yy,4,1,c);
        if(x<66&&x+4>62&&yy>=FIELD_T) rect_fast(62,yy,4,1,COL_YELLOW);
    }
}
static void serve_ball(int toward_cpu){
    int sp=14+round_no*2; if(sp>26)sp=26;
    ball_x=62; ball_y=96; ball_fx=0; ball_fy=0;
    ball_vx=toward_cpu?sp:-sp;
    ball_vy=rnd_range(13)-6;
    serve_timer=36;
}
static void reset_positions(void){
    pike_x=26; pike_y=92; cpu_x=99; cpu_y=92;
}
/* rebate na lanca: angulo pela altura do impacto */
static void pike_bounce(int px,int py,int dir){
    int off=(ball_y+2)-(py+7);
    int sp=absi(ball_vx)+1; if(sp>30)sp=30;
    ball_vx=dir*sp;
    ball_vy=clampi(off*3,-18,18);
    if(ball_vy==0) ball_vy=dir>0?3:-3;
    ball_x=dir>0?px+3:px-4; ball_fx=0;
    sfx_start(1);
}
/* 0 segue, 1 jogador derrubou CPU, 2 CPU derrubou jogador */
static int step_ball(void){
    int lake;
    if(serve_timer>0){ serve_timer--; return 0; }
    lake=in_lake(ball_x+2,ball_y+2);
    ball_in_lake=lake;
    ball_fx+=lake?ball_vx/2:ball_vx;
    ball_fy+=lake?ball_vy/2:ball_vy;
    while(ball_fx>=8||ball_fx<=-8){
        int dir=ball_fx>=8?1:-1;
        ball_fx-=dir*8; ball_x+=dir;
        if(ball_vx<0&&ball_x<=pike_x+3&&ball_x+4>=pike_x&&
           ball_y+4>=pike_y-2&&ball_y<pike_y+14){ pike_bounce(pike_x,pike_y,1); break; }
        if(ball_vx>0&&ball_x+4>=cpu_x&&ball_x<=cpu_x+3&&
           ball_y+4>=cpu_y-2&&ball_y<cpu_y+14){ pike_bounce(cpu_x,cpu_y,-1); break; }
        if(ball_x<CASTLE_W){
            int top=70+player_sink*3;
            if(ball_y+4>top){ player_sink++; hits_taken++; sfx_start(8);
                draw_castle(0);
                if(player_sink>=MAX_SINK) return 2;
                serve_ball(0); return 0;
            }
            ball_x=CASTLE_W; ball_vx=-ball_vx; ball_fx=0; sfx_start(2); break;
        }
        if(ball_x+4>128-CASTLE_W){
            int top=70+cpu_sink*3;
            if(ball_y+4>top){ cpu_sink++; hits_dealt++; score+=100;
                sfx_start(8); draw_castle(1);
                if(cpu_sink>=MAX_SINK) return 1;
                serve_ball(1); return 0;
            }
            ball_x=128-CASTLE_W-4; ball_vx=-ball_vx; ball_fx=0;
            sfx_start(2); break;
        }
    }
    while(ball_fy>=8||ball_fy<=-8){
        int dir=ball_fy>=8?1:-1;
        ball_fy-=dir*8; ball_y+=dir;
        if(ball_y<FIELD_T){ ball_y=FIELD_T; ball_vy=-ball_vy; ball_fy=0;
            sfx_start(2); break; }
        if(ball_y+4>FIELD_B){ ball_y=FIELD_B-4; ball_vy=-ball_vy;
            ball_fy=0; sfx_start(2); break; }
    }
    return 0;
}
static void move_cpu(void){
    int target, sp=2;
    if(round_no>=3) sp=3;
    cpu_err_t--;
    if(cpu_err_t<=0){ cpu_err=rnd_range(25)-12; cpu_err_t=50; }
    target=(ball_vx>0?ball_y-5:92)+cpu_err;
    target=clampi(target,FIELD_T+2,FIELD_B-16);
    if(cpu_y<target) cpu_y+=sp;
    else if(cpu_y>target) cpu_y-=sp;
    cpu_y=clampi(cpu_y,FIELD_T+2,FIELD_B-16);
    cpu_x=99;
}
static void pause_sfx(int frames){
    int i; for(i=0;i<frames;i++){ sfx_tick(1); frame_wait(); frame_no++; }
    sound_off();
}
static void play_game(void){
    unsigned int last=ticks;
    score=0; rounds_won=0; round_no=1; hits_dealt=0; hits_taken=0;
    for(;;){
        int result=0;
        player_sink=0; cpu_sink=0;
        reset_positions(); draw_field();
        serve_ball(rnd_range(2));
        draw_pike(pike_x,pike_y,COL_YELLOW);
        draw_pike(cpu_x,cpu_y,COL_RED);
        draw_ball();
        last=ticks;
        while(result==0){
            int input,dt,step,obx=ball_x,oby=ball_y;
            int opx=pike_x,opy=pike_y,ocx=cpu_x,ocy=cpu_y;
            dt=frame_dt(&last); frame_no++;
            input=read_input();
            if(input&MOVE_LEFT) pike_x-=3;
            if(input&MOVE_RIGHT) pike_x+=3;
            if(input&MOVE_UP) pike_y-=3;
            if(input&MOVE_DOWN) pike_y+=3;
            pike_x=clampi(pike_x,CASTLE_W+2,58);
            pike_y=clampi(pike_y,FIELD_T+2,FIELD_B-16);
            for(step=0;step<dt&&result==0;step++){
                move_cpu(); result=step_ball();
            }
            if(pike_x!=opx||pike_y!=opy){ erase_pike(opx,opy);
                draw_pike(pike_x,pike_y,COL_YELLOW); }
            if(cpu_x!=ocx||cpu_y!=ocy){ erase_pike(ocx,ocy);
                draw_pike(cpu_x,cpu_y,COL_RED); }
            if(ball_x!=obx||ball_y!=oby){ erase_ball_at(obx,oby); draw_ball(); }
            draw_hud(0); sfx_tick(dt);
            frame_wait();
        }
        if(result==1){
            rounds_won++; score+=500; sfx_start(5); pause_sfx(44);
            round_no++; continue;
        }
        sfx_start(4); pause_sfx(30);
        return;
    }
}
static void title_screen(void){
    score=0; round_no=1; rounds_won=0;
    player_sink=2; cpu_sink=4;
    reset_positions(); draw_field();
    ball_x=62; ball_y=80; draw_ball();
    draw_pike(pike_x,pike_y,COL_YELLOW);
    draw_pike(cpu_x,cpu_y,COL_RED);
    panel(14,30,100,52);
    draw_text_c(38,"CASTLE",COL_RED,3);
    draw_text_c(36,"CASTLE",COL_YELLOW,3);
    draw_text_c(54,"GUARD",COL_RED,3);
    draw_text_c(52,"GUARD",COL_YELLOW,3);
    draw_text_c(70,"CP400 - MC-1000",COL_GREEN,1);
    draw_text_c(150,"REBATA A BOLA DE FOGO",COL_YELLOW,1);
    draw_text_c(160,"AFUNDE O CASTELO RIVAL",COL_GREEN,1);
    draw_text_c(170,"O P Q A MOVE A LANCA",COL_GREEN,1);
    title_wait();
}
static void game_over_screen(void){
    panel(14,58,100,78);
    draw_text_c(68,"CASTELO CAIU",COL_RED,2);
    draw_text_c(66,"CASTELO CAIU",COL_YELLOW,2);
    draw_text(26,90,"PONTOS",COL_GREEN,1); draw_num(56,90,score,5,COL_YELLOW);
    draw_text(26,100,"RODADAS",COL_GREEN,1);
    draw_num(56,100,(unsigned int)rounds_won,2,COL_YELLOW);
    draw_text(26,110,"RECORDE",COL_GREEN,1); draw_num(56,110,hi_score,5,COL_YELLOW);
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
