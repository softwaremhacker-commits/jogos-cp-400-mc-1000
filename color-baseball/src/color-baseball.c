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
/* COLOR BASEBALL MC-1000 - conversao homebrew CP 400/CoCo.
   Referencia: Color Baseball (Tandy 26-3095, 1983, cartucho 8 KB,
   exige 16 KB): beisebol visto de cima, times vermelho e azul,
   arremesso com tipos de bola, rebatida por tempo, defesa e
   corrida de bases. Aqui: partida de 3 entradas contra o
   computador, voce arremessa na parte alta e rebate na baixa
   (sem nomes/medias editaveis nem 2 jogadores). Implementacao
   original, sem ROM/codigo/arte copiados. Sequencia 01
   "CP 400 - MC 1000". Credito: Dr. Marcelo Coelho Silva,
   OAB-ES 28266. CG6 CSS=0 (verde do campo, amarelo da terra). */
#define HUD_H 22
int inning, half_inning, outs, strikes, balls_count, bases_mask;
int score_cpu, game_state, pitch_x, pitch_y, last_result;
int pitch_type, swings, hits_made;
static int state_timer, pitch_vy, pitch_curve, cpu_swing_y;
static int ball_tx, ball_ty, ball_sx, ball_sy, ball_t, ball_steps;
static char msg[24];
static unsigned char under[16];
static const int base_x[4]={64,96,64,32};
static const int base_y[4]={156,124,92,124};
static void set_msg(const char*s){ int i; for(i=0;i<23&&s[i];i++)msg[i]=s[i]; msg[i]=0; }
static void draw_scoreboard(void){
    rect_fast(0,0,128,HUD_H,COL_BLUE);
    rect_fast(0,HUD_H-1,128,1,COL_YELLOW);
    draw_text(2,3,"CPU",COL_RED,1); draw_num(18,3,(unsigned int)score_cpu,2,COL_YELLOW);
    draw_text(34,3,"VOCE",COL_GREEN,1); draw_num(54,3,score,2,COL_YELLOW);
    draw_text(70,3,"ENT",COL_GREEN,1); draw_num(86,3,(unsigned int)inning,1,COL_YELLOW);
    draw_text(94,3,half_inning?"BAIXA":"ALTA",COL_YELLOW,1);
    draw_text(2,12,"BOLAS",COL_GREEN,1); draw_num(26,12,(unsigned int)balls_count,1,COL_YELLOW);
    draw_text(38,12,"STRIKES",COL_GREEN,1); draw_num(70,12,(unsigned int)strikes,1,COL_YELLOW);
    draw_text(82,12,"OUTS",COL_GREEN,1); draw_num(102,12,(unsigned int)outs,1,COL_YELLOW);
    mirror_score();
}
static void draw_msg(void){
    rect_fast(0,182,128,10,COL_BLUE);
    draw_text_c(184,msg,COL_YELLOW,1);
}
static void line_plot(int x0,int y0,int x1,int y1,unsigned char c){
    int i,steps=absi(x1-x0);
    if(absi(y1-y0)>steps) steps=absi(y1-y0);
    if(steps==0) steps=1;
    for(i=0;i<=steps;i++)
        plot(x0+(x1-x0)*i/steps,y0+(y1-y0)*i/steps,c);
}
static void draw_field(void){
    int i;
    rect_fast(0,HUD_H,128,192-HUD_H,COL_GREEN);
    /* terra do diamante */
    line_plot(64,156,96,124,COL_YELLOW); line_plot(96,124,64,92,COL_YELLOW);
    line_plot(64,92,32,124,COL_YELLOW); line_plot(32,124,64,156,COL_YELLOW);
    line_plot(64,156,120,100,COL_YELLOW); line_plot(64,156,8,100,COL_YELLOW);
    rect_fast(58,118,12,10,COL_YELLOW); /* monte */
    for(i=0;i<4;i++) rect_fast(base_x[i]-2,base_y[i]-2,5,5,COL_YELLOW);
    /* defensores */
    rect_fast(62,86,4,6,COL_RED); rect_fast(24,112,4,6,COL_RED);
    rect_fast(100,112,4,6,COL_RED); rect_fast(14,52,4,6,COL_RED);
    rect_fast(62,40,4,6,COL_RED); rect_fast(110,52,4,6,COL_RED);
    /* arremessador e rebatedor */
    rect_fast(62,120,4,7,half_inning?COL_RED:COL_BLUE);
    rect_fast(half_inning?72:52,150,4,9,half_inning?COL_BLUE:COL_RED);
    rect_fast(half_inning?76:48,144,2,8,COL_YELLOW); /* taco */
    /* corredores */
    for(i=1;i<4;i++) if(bases_mask&(1<<(i-1)))
        rect_fast(base_x[i]-2,base_y[i]-9,4,7,COL_BLUE);
    draw_scoreboard(); draw_msg();
}
static unsigned char get_pixel(int x,int y){
    unsigned char b=*(volatile unsigned char*)(0x8000+y*32+(x>>2));
    return (unsigned char)((b>>(6-(x&3)*2))&3);
}
static void save_under(int x,int y){
    int i,j;
    for(j=0;j<4;j++) for(i=0;i<4;i++) under[j*4+i]=get_pixel(x+i,y+j);
}
static void restore_under(int x,int y){
    int i,j;
    for(j=0;j<4;j++) for(i=0;i<4;i++) plot(x+i,y+j,under[j*4+i]);
}
static void draw_ball_at(int x,int y){
    save_under(x,y);
    rect_fast(x,y,3,3,COL_YELLOW); plot(x+1,y+1,COL_RED);
}
static void new_batter(void){
    strikes=0; balls_count=0;
    game_state=0; state_timer=half_inning?40:0;
    pitch_x=64; pitch_y=122; last_result=0;
    set_msg(half_inning?"CPU ARREMESSA":"ESCOLHA E ARREMESSE");
    draw_field();
}
static void add_runs(int n){
    if(half_inning) score+=(unsigned int)n; else score_cpu+=n;
}
static void advance_runners(int bases){
    int i,runs=0,newmask=0;
    for(i=3;i>=1;i--) if(bases_mask&(1<<(i-1))){
        if(i+bases>=4) runs++;
        else newmask|=1<<(i+bases-1);
    }
    if(bases>=4) runs++;
    else newmask|=1<<(bases-1);
    bases_mask=newmask; add_runs(runs);
}
static void walk_batter(void){
    int runs=0;
    if((bases_mask&7)==7) runs=1;
    if(bases_mask&1){ if(bases_mask&2) bases_mask|=4; bases_mask|=2; }
    bases_mask|=1; add_runs(runs);
}
static void end_at_bat_pause(int result,const char*m){
    last_result=result; set_msg(m);
    game_state=2; state_timer=55; draw_field();
}
static void register_out(const char*m){
    outs++; end_at_bat_pause(8,m);
}
static void hit_outcome(int quality){
    /* quality 0 fraco,1 bom,2 perfeito */
    int r=rnd_range(100), bases;
    hits_made++;
    if(quality==2&&r<45) bases=4;
    else if(quality==2) bases=3;
    else if(quality==1&&r<25) bases=2;
    else if(quality==1) bases=1;
    else if(r<55){ register_out("DEFESA PEGOU - OUT"); return; }
    else bases=1;
    advance_runners(bases);
    ball_sx=64; ball_sy=152;
    ball_tx=bases==4?64:(bases==1?104:(bases==2?64:24));
    ball_ty=bases==4?30:(bases==2?48:76);
    ball_t=0; ball_steps=22;
    last_result=3+bases;
    set_msg(bases==4?"HOME RUN!":(bases==3?"TRIPLA!":
            (bases==2?"DUPLA!":"SIMPLES!")));
    game_state=3; draw_field();
    pitch_x=ball_sx; pitch_y=ball_sy; draw_ball_at(pitch_x,pitch_y);
}
static void swing(int timing){
    /* timing: diferenca de pitch_y p o ponto ideal 152 */
    int a=absi(timing);
    swings++;
    if(a>10){ strikes++; sfx_start(2);
        if(strikes>=3) register_out("STRIKEOUT!");
        else end_at_bat_pause(1,"SWING - STRIKE");
        return; }
    if(a>6){ if(strikes<2) strikes++; sfx_start(3);
        end_at_bat_pause(3,"FOUL"); return; }
    sfx_start(1);
    hit_outcome(a<=2?2:(a<=4?1:0));
}
static void take_pitch(void){
    if(absi(pitch_x-64)<=4){ strikes++; sfx_start(2);
        if(strikes>=3) register_out("STRIKE - OUT");
        else end_at_bat_pause(1,"STRIKE");
    } else { balls_count++; sfx_start(3);
        if(balls_count>=4){ walk_batter(); end_at_bat_pause(9,"WALK"); }
        else end_at_bat_pause(2,"BOLA");
    }
}
static void start_pitch(int type){
    pitch_type=type;
    pitch_x=64; pitch_y=122;
    pitch_vy=type==1?5:(type==2?2:3);
    pitch_curve=type==3?-1:(type==4?1:0);
    if(type==0&&rnd_range(3)==0) pitch_x=58+rnd_range(13);
    game_state=1;
    cpu_swing_y=152+(rnd_range(15)-7)+(type==1?4:(type==3||type==4?3:0));
    draw_field(); draw_ball_at(pitch_x,pitch_y);
    sfx_start(3);
}
static void next_half_or_end(void){
    outs=0; bases_mask=0;
    if(half_inning==0){ half_inning=1; new_batter(); return; }
    half_inning=0; inning++;
    if(inning>3&&(int)score!=score_cpu){ game_state=4; return; }
    new_batter();
}
static void after_pause(void){
    if(outs>=3) next_half_or_end();
    else if(last_result==8||last_result==9||
            (last_result>=4&&last_result<=7)) new_batter();
    else { game_state=0; state_timer=half_inning?35:0;
        set_msg(half_inning?"CPU ARREMESSA":"ESCOLHA E ARREMESSE");
        draw_field(); }
}
static void play_game(void){
    int prev=0xFFFF; unsigned int last=ticks;
    score=0; score_cpu=0; inning=1; half_inning=0;
    outs=0; bases_mask=0; swings=0; hits_made=0;
    new_batter();
    while(game_state!=4){
        int input,dt;
        dt=frame_dt(&last); frame_no++;
        input=read_input();
        if(game_state==0){
            if(half_inning){
                state_timer-=dt;
                if(state_timer<=0) start_pitch(rnd_range(5));
            } else if((input&MOVE_FIRE)&&!(prev&MOVE_FIRE)){
                int type=0;
                if(input&MOVE_DOWN) type=1;
                else if(input&MOVE_UP) type=2;
                else if(input&MOVE_LEFT) type=3;
                else if(input&MOVE_RIGHT) type=4;
                start_pitch(type);
            }
        } else if(game_state==1){
            int step;
            for(step=0;step<dt&&game_state==1;step++){
                restore_under(pitch_x,pitch_y);
                pitch_y+=pitch_vy;
                pitch_x+=pitch_curve;
                if(pitch_y>=146&&pitch_curve!=0&&pitch_y<152)
                    pitch_x+=pitch_curve;
                if(half_inning){
                    if((input&MOVE_FIRE)&&!(prev&MOVE_FIRE)){
                        swing(pitch_y-152); break;
                    }
                    if(pitch_y>=158){ take_pitch(); break; }
                } else {
                    if(pitch_y>=cpu_swing_y){
                        if(rnd_range(100)<22) take_pitch();
                        else swing(pitch_y-152);
                        break;
                    }
                    if(pitch_y>=158){ take_pitch(); break; }
                }
                draw_ball_at(pitch_x,pitch_y);
            }
        } else if(game_state==3){
            restore_under(pitch_x,pitch_y);
            ball_t+=dt;
            if(ball_t>=ball_steps){
                game_state=2; state_timer=45; draw_field();
            } else {
                pitch_x=ball_sx+(ball_tx-ball_sx)*ball_t/ball_steps;
                pitch_y=ball_sy+(ball_ty-ball_sy)*ball_t/ball_steps;
                draw_ball_at(pitch_x,pitch_y);
            }
        } else if(game_state==2){
            state_timer-=dt;
            if(state_timer<=0) after_pause();
        }
        prev=input; sfx_tick(dt);
        if(game_state!=4) frame_wait();
    }
    sfx_start((int)score>score_cpu?5:4);
    { int i; for(i=0;i<44;i++){ sfx_tick(1); frame_wait(); } }
    sound_off();
}
static void title_screen(void){
    score=0; score_cpu=0; inning=1; half_inning=1;
    outs=0; strikes=0; balls_count=0; bases_mask=5;
    set_msg("3 ENTRADAS VS CPU");
    draw_field();
    panel(9,34,110,50);
    draw_text_c(40,"COLOR",COL_RED,3);
    draw_text_c(38,"COLOR",COL_YELLOW,3);
    draw_text_c(58,"BASEBALL",COL_RED,3);
    draw_text_c(56,"BASEBALL",COL_YELLOW,3);
    draw_text_c(94,"REBATA NO TEMPO CERTO",COL_YELLOW,1);
    draw_text_c(104,"ARREMESSE C DIRECAO+FOGO",COL_GREEN,1);
    draw_text_c(114,"CP400 - MC-1000",COL_GREEN,1);
    title_wait();
}
static void game_over_screen(void){
    panel(14,52,100,86);
    draw_text_c(60,(int)score>score_cpu?"VOCE VENCEU!":"CPU VENCEU",COL_RED,2);
    draw_text_c(58,(int)score>score_cpu?"VOCE VENCEU!":"CPU VENCEU",COL_YELLOW,2);
    draw_text(26,84,"VOCE",COL_GREEN,1); draw_num(52,84,score,2,COL_YELLOW);
    draw_text(26,94,"CPU",COL_RED,1); draw_num(52,94,(unsigned int)score_cpu,2,COL_YELLOW);
    draw_text(26,104,"RECORDE",COL_GREEN,1); draw_num(56,104,hi_score,5,COL_YELLOW);
    draw_text_c(122,"FOGO VOLTA",COL_GREEN,1);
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
