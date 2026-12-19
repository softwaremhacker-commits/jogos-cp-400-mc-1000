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
/* SHOOTING GALLERY MC-1000 - conversao homebrew CP 400/CoCo.
   Referencia: Shooting Gallery (Tandy 26-3088, 1982, Datasoft,
   exige 16 KB): fileiras de alvos moveis - corujas 10, patos 20,
   coelhos 30, rostos sorrindo 40 (carrancudo: 0 e nasce um coelho),
   olho-de-boi 50 (inverte o sentido das fileiras), diamante 60
   (+4 balas). Balas limitadas, diminuindo 2 por rodada ate 26;
   limpar tudo da bonus de 30 por bala restante e o urso de bonus
   (100 por acerto, inverte e acelera). Original, sem ROM/copia.
   Sequencia 01 "CP 400 - MC 1000". Credito: Dr. Marcelo Coelho
   Silva, OAB-ES 28266. CG6 CSS=0. */
#define HUD_H 14
#define ROWS 5
#define PER_ROW 6
#define MAX_T (ROWS*PER_ROW+4)
#define GUN_Y 176
/* tipos: 0 coruja 1 pato 2 coelho 3 rosto 4 olho 5 diamante 6 urso */
int gun_x, bullets, round_no, targets_left, shots_fired, hits;
int bear_active, bear_x, bear_dir, bear_hits, face_smiling;
static int tx[MAX_T], ty[MAX_T], ttype[MAX_T], talive[MAX_T], trow[MAX_T];
static int row_dir[ROWS], row_speed[ROWS], row_acc[ROWS];
static int bullet_x, bullet_y, bullet_on, face_timer;
static const unsigned char type_points[7]={10,20,30,40,50,60,100};
static const unsigned char type_color[7]={3,1,0,1,3,0,3};
static int hud_score=-1,hud_bul=-1,hud_round=-1;
static void draw_hud(int force){
    if(force){ rect_fast(0,0,128,HUD_H,COL_BLUE);
        rect_fast(0,HUD_H-1,128,1,COL_GREEN);
        draw_text(2,4,"PONTOS",COL_GREEN,1);
        draw_text(56,4,"BALAS",COL_GREEN,1);
        draw_text(94,4,"RODADA",COL_GREEN,1);
        hud_score=hud_bul=hud_round=-1; }
    if((int)score!=hud_score){ hud_score=(int)score;
        rect_fast(28,4,20,5,COL_BLUE); draw_num(28,4,score,5,COL_YELLOW);
        mirror_score(); }
    if(bullets!=hud_bul){ hud_bul=bullets;
        rect_fast(80,4,8,5,COL_BLUE);
        draw_num(80,4,(unsigned int)(bullets<0?0:bullets),2,COL_YELLOW); }
    if(round_no!=hud_round){ hud_round=round_no;
        rect_fast(120,4,8,5,COL_BLUE);
        draw_num(120,4,(unsigned int)round_no,2,COL_YELLOW); }
}
static int row_y(int r){ return 26+r*24; }
static void draw_target(int i){
    int x=tx[i],y=ty[i],t=ttype[i];
    unsigned char c=type_color[t];
    if(!talive[i]){ rect_fast(x,y,12,12,COL_BLUE); return; }
    rect_fast(x,y,12,12,COL_BLUE);
    if(t==0){ /* coruja */
        rect_fast(x+2,y+2,8,9,c); plot(x+4,y+5,COL_YELLOW);
        plot(x+7,y+5,COL_YELLOW); plot(x+5,y+8,COL_YELLOW);
        plot(x+2,y+1,c); plot(x+9,y+1,c);
    } else if(t==1){ /* pato */
        rect_fast(x+1,y+6,9,5,c); rect_fast(x+7,y+2,4,5,c);
        rect_fast(x+10,y+4,2,2,COL_RED); plot(x+8,y+4,COL_BLUE);
    } else if(t==2){ /* coelho */
        rect_fast(x+3,y+5,7,6,c); rect_fast(x+4,y,2,5,c);
        rect_fast(x+7,y,2,5,c); plot(x+5,y+7,COL_RED);
    } else if(t==3){ /* rosto */
        rect_fast(x+2,y+1,8,10,c); plot(x+4,y+4,COL_BLUE);
        plot(x+7,y+4,COL_BLUE);
        if(face_smiling){ plot(x+4,y+7,COL_BLUE); plot(x+5,y+8,COL_BLUE);
            plot(x+6,y+8,COL_BLUE); plot(x+7,y+7,COL_BLUE); }
        else { plot(x+4,y+8,COL_RED); plot(x+5,y+7,COL_RED);
            plot(x+6,y+7,COL_RED); plot(x+7,y+8,COL_RED); }
    } else if(t==4){ /* olho de boi */
        rect_fast(x+1,y+1,10,10,COL_YELLOW);
        rect_fast(x+3,y+3,6,6,COL_RED); rect_fast(x+5,y+5,2,2,COL_YELLOW);
    } else if(t==5){ /* diamante */
        plot(x+5,y,COL_GREEN); plot(x+6,y,COL_GREEN);
        rect_fast(x+3,y+2,6,3,COL_GREEN); rect_fast(x+4,y+5,4,3,COL_YELLOW);
        plot(x+5,y+9,COL_YELLOW); plot(x+6,y+9,COL_YELLOW);
    } else { /* urso 16x12 desenhado a parte */
        rect_fast(x,y+3,15,7,c); rect_fast(x+11,y,5,6,c);
        plot(x+12,y-1,c); plot(x+15,y-1,c);
        rect_fast(x+2,y+10,3,2,c); rect_fast(x+10,y+10,3,2,c);
        plot(x+14,y+2,COL_YELLOW);
    }
}
static void draw_scene(void){
    int r,i;
    rect_fast(0,HUD_H,128,192-HUD_H,COL_BLUE);
    for(r=0;r<ROWS;r++){
        rect_fast(0,row_y(r)+13,128,2,COL_GREEN);
        rect_fast(0,row_y(r)-4,128,1,COL_RED);
    }
    rect_fast(0,GUN_Y+10,128,192-GUN_Y-10,COL_RED);
    for(i=0;i<MAX_T;i++) if(talive[i]) draw_target(i);
    draw_hud(1);
}
static void draw_gun(void){
    rect_fast(gun_x-6,GUN_Y+6,13,5,COL_GREEN);
    rect_fast(gun_x-1,GUN_Y-4,3,11,COL_YELLOW);
    plot(gun_x,GUN_Y-5,COL_RED);
}
static void erase_gun(int x){
    rect_fast(x-6,GUN_Y-5,13,16,COL_BLUE);
    rect_fast(0,GUN_Y+10,128,2,COL_RED);
}
static int add_target(int type,int row,int x){
    int i;
    for(i=0;i<MAX_T;i++) if(!talive[i]){
        talive[i]=1; ttype[i]=type; trow[i]=row;
        tx[i]=x; ty[i]=row_y(row); targets_left++;
        draw_target(i); return i;
    }
    return -1;
}
static void setup_round(void){
    int r,i;
    for(i=0;i<MAX_T;i++) talive[i]=0;
    targets_left=0; bullet_on=0; bear_active=0; bear_hits=0;
    face_smiling=1; face_timer=90;
    bullets=40-(round_no-1)*2; if(bullets<26)bullets=26;
    for(r=0;r<ROWS;r++){
        row_dir[r]=(r&1)?-1:1;
        row_speed[r]=1+(round_no>3?1:0)+(r==2?1:0);
        row_acc[r]=0;
    }
    draw_scene();
    for(r=0;r<ROWS;r++)
        for(i=0;i<PER_ROW;i++)
            add_target(r<3?r:(r==3?3:1),r,4+i*21+(r&1)*8);
    /* especiais nas fileiras de cima */
    add_target(4,0,64); add_target(5,1,32);
    draw_hud(1);
}
static void spawn_bunny(void){
    add_target(2,2,rnd_range(110));
}
static void hit_target(int i){
    int t=ttype[i], r;
    talive[i]=0; targets_left--;
    rect_fast(tx[i],ty[i],12,12,COL_BLUE);
    if(t==3&&!face_smiling){
        sfx_start(4); spawn_bunny(); return; /* 0 pontos + coelho */
    }
    score+=(unsigned int)type_points[t]; hits++; sfx_start(3);
    if(t==4) for(r=0;r<ROWS;r++) row_dir[r]=-row_dir[r];
    if(t==5) bullets+=4;
}
static void start_bear(void){
    int i;
    bear_active=1; bear_x=-16; bear_dir=1; bear_hits=0;
    for(i=0;i<MAX_T;i++) talive[i]=0;
    talive[0]=1; ttype[0]=6; trow[0]=2; tx[0]=bear_x; ty[0]=row_y(2);
    draw_scene(); draw_gun();
}
/* 0 segue, 1 rodada limpa->urso, 2 urso saiu, 3 sem balas */
static int step_game(void){
    int i,r;
    face_timer--;
    if(face_timer<=0){ face_timer=90; face_smiling=!face_smiling;
        for(i=0;i<MAX_T;i++) if(talive[i]&&ttype[i]==3) draw_target(i); }
    if(bear_active){
        tx[0]=bear_x;
        rect_fast(bear_x-2,ty[0]-2,20,16,COL_BLUE);
        bear_x+=bear_dir*(1+bear_hits/2);
        tx[0]=bear_x;
        if(bear_x>130||bear_x<-20){ bear_active=0; talive[0]=0; return 2; }
        draw_target(0);
    } else {
        /* uma fileira por passo (desenho incremental barato):
           cada fileira anda a cada ROWS passos, 2 px por vez */
        static int row_cursor;
        r=row_cursor; row_cursor++;
        if(row_cursor>=ROWS) row_cursor=0;
        row_acc[r]+=row_speed[r];
        if(row_acc[r]>=1){
            row_acc[r]=0;
            for(i=0;i<MAX_T;i++) if(talive[i]&&trow[i]==r){
                rect_fast(tx[i],ty[i],12,12,COL_BLUE);
                tx[i]+=row_dir[r]*2;
                if(tx[i]>124) tx[i]=-12;
                if(tx[i]<-12) tx[i]=124;
                draw_target(i);
            }
        }
    }
    if(bullet_on){
        rect_fast(bullet_x,bullet_y,2,5,COL_BLUE);
        bullet_y-=6;
        if(bullet_y<HUD_H+2){ bullet_on=0; }
        else {
            rect_fast(bullet_x,bullet_y,2,5,COL_YELLOW);
            for(i=0;i<MAX_T;i++) if(talive[i]){
                int w=ttype[i]==6?16:12;
                if(bullet_x+2>tx[i]&&bullet_x<tx[i]+w&&
                   bullet_y<ty[i]+12&&bullet_y+5>ty[i]){
                    bullet_on=0;
                    rect_fast(bullet_x,bullet_y,2,5,COL_BLUE);
                    if(ttype[i]==6){
                        score+=100; hits++; bear_hits++;
                        bear_dir=-bear_dir; sfx_start(3);
                    } else hit_target(i);
                    break;
                }
            }
        }
    }
    if(!bear_active&&targets_left<=0) return 1;
    if(bullets<=0&&!bullet_on&&!bear_active) return 3;
    if(bullets<=0&&!bullet_on&&bear_active) return 2;
    return 0;
}
static void pause_sfx(int frames){
    int i; for(i=0;i<frames;i++){ sfx_tick(1); frame_wait(); frame_no++; }
    sound_off();
}
static void play_game(void){
    int prev=0xFFFF; unsigned int last=ticks;
    score=0; round_no=1; shots_fired=0; hits=0; gun_x=64;
    setup_round(); draw_gun();
    for(;;){
        int input,dt,step,result=0,ogx=gun_x;
        dt=frame_dt(&last); frame_no++;
        input=read_input();
        if(input&MOVE_LEFT) gun_x-=3;
        if(input&MOVE_RIGHT) gun_x+=3;
        gun_x=clampi(gun_x,8,120);
        if((input&MOVE_FIRE)&&!(prev&MOVE_FIRE)&&!bullet_on&&bullets>0){
            bullets--; shots_fired++; bullet_on=1;
            bullet_x=gun_x-1; bullet_y=GUN_Y-8; sfx_start(8);
        }
        prev=input;
        for(step=0;step<dt&&result==0;step++) result=step_game();
        if(gun_x!=ogx){ erase_gun(ogx); draw_gun(); }
        draw_hud(0); sfx_tick(dt);
        if(result==1){
            score+=(unsigned int)bullets*30;
            sfx_start(5); pause_sfx(44);
            bullets=20; /* balas so p o urso */
            start_bear(); draw_hud(1);
            prev=0xFFFF; last=ticks; continue;
        }
        if(result==2){
            round_no++; setup_round(); draw_gun();
            prev=0xFFFF; last=ticks; continue;
        }
        if(result==3){ sfx_start(4); pause_sfx(30); return; }
        frame_wait();
    }
}
static void title_screen(void){
    int i;
    score=0; round_no=1; gun_x=64; face_smiling=1;
    for(i=0;i<MAX_T;i++) talive[i]=0;
    targets_left=0;
    for(i=0;i<ROWS;i++){ row_dir[i]=1; row_speed[i]=1; row_acc[i]=0; }
    draw_scene();
    add_target(0,0,10); add_target(1,1,40); add_target(2,2,70);
    add_target(3,3,30); add_target(4,0,90); add_target(5,4,90);
    bullets=40; draw_hud(1); draw_gun();
    panel(9,58,110,46);
    draw_text_c(64,"SHOOTING",COL_RED,3);
    draw_text_c(62,"SHOOTING",COL_YELLOW,3);
    draw_text_c(82,"GALLERY",COL_RED,3);
    draw_text_c(80,"GALLERY",COL_YELLOW,3);
    draw_text_c(150,"O P MOVE  M ATIRA",COL_YELLOW,1);
    draw_text_c(160,"CUIDADO C O ROSTO TRISTE",COL_GREEN,1);
    draw_text_c(170,"CP400 - MC-1000",COL_GREEN,1);
    title_wait();
}
static void game_over_screen(void){
    panel(14,58,100,78);
    draw_text_c(68,"SEM BALAS",COL_RED,2);
    draw_text_c(66,"SEM BALAS",COL_YELLOW,2);
    draw_text(26,90,"PONTOS",COL_GREEN,1); draw_num(56,90,score,5,COL_YELLOW);
    draw_text(26,100,"RODADA",COL_GREEN,1);
    draw_num(56,100,(unsigned int)round_no,2,COL_YELLOW);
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
