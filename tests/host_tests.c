/*
 * Native host tests compile the real application logic and font/translation
 * modules. Only PS2 hardware APIs are substituted. The rasterizer is a
 * logical preview, not PS2 GS or analog signal emulation.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../ui_text.h"

static int text_count, bounds_errors, glyph_errors, cases;
static void check_text(float x,float y,const char *s,int scale)
{
    ++text_count;
    if (x < -0.5f || x+ui_text_width(s,scale) > 640.5f ||
        y < -0.5f || y+7*scale > 480.5f) {
        fprintf(stderr,"text out of bounds: (%.1f,%.1f) scale %d [%s]\n",x,y,scale,s);
        ++bounds_errors;
    }
    const char *q = s;
    uint32_t cp;
    while ((cp = ui_next_codepoint(&q))) {
        if (cp == ' ') continue;
        const unsigned char *g = ui_glyph(cp);
        if (cp != '?' && !memcmp(g,ui_glyph('?'),7)) {
            fprintf(stderr,"missing glyph codepoint U+%04x in [%s]\n",cp,s);
            ++glyph_errors;
        }
    }
}

#define CRT_TEST_TEXT check_text
#define main ps2_program_main
#include "../main.c"
#undef main

static int stops, init_calls, tone_calls, pulse_calls;
int audio_test_init(void) {++init_calls;return 0;}
void audio_test_stop(void) {++stops;}
void audio_test_quit(void) {}
int audio_test_tone(int channel,int frequency) {(void)channel;(void)frequency;++tone_calls;return 0;}
int audio_test_pulse(void) {++pulse_calls;return 0;}
int audio_test_pulse_update(void) {return 0;}
const char *audio_test_error(void) {return "ERROR PCM PLAYBACK";}

#define CHECK(v) do { ++cases; if (!(v)) {fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#v);exit(1);} } while (0)
static void press(unsigned int b) {
    process_input(b); old_buttons = b;
    process_input(0); old_buttons = 0;
}
static void capture(const char *dir,const char *name,int language,int mode) {
    if (!dir) return;
    char path[512];
    snprintf(path,sizeof path,"%s/%s-%s-%d.ppm",dir,name,language?"ru":"en",mode);
    FILE *f=fopen(path,"wb"); assert(f);
    fprintf(f,"P6\n%d %d\n255\n",gs->Width,gs->Height);
    assert(fwrite(framebuffer,3,(size_t)gs->Width*gs->Height,f)==(size_t)gs->Width*gs->Height);
    fclose(f);
}
static void test_font(void)
{
    CHECK(ui_text_width("",2)==0);
    CHECK(ui_text_width("ABC",2)==34);
    CHECK(ui_text_width("АБВ",2)==34);
    CHECK(ui_text_width("Ёж",2)==22);
    CHECK(ui_text_width("AЯ-1",1)==23);
    for (unsigned int cp=0x410;cp<=0x42f;++cp) {
        CHECK(memcmp(ui_glyph(cp),ui_glyph('?'),7)!=0);
        CHECK(!memcmp(ui_glyph(cp),ui_glyph(cp+0x20),7));
    }
    CHECK(!memcmp(ui_glyph(0x401),ui_glyph(0x451),7));
    CHECK(memcmp(ui_glyph(0x401),ui_glyph('?'),7)!=0);
    const char *bad="\xc2";
    CHECK(ui_next_codepoint(&bad)=='?');
    CHECK(ui_next_codepoint(&bad)==0);
}

static void test_controls(void)
{
    pattern=PATTERN_GEOMETRY; menu_open=0; about_open=0; ui_language_ru=0;
    CHECK(!strcmp(ui_tr("COLOR"),"COLOR"));
    press(PAD_SQUARE); CHECK(menu_open && menu_selection==PATTERN_GEOMETRY);
    press(PAD_L1); CHECK(ui_language_ru==1);
    CHECK(!strcmp(ui_tr("COLOR"),"ЦВЕТ"));
    process_input(PAD_L1);old_buttons=PAD_L1;
    int lang=ui_language_ru;
    process_input(PAD_L1); CHECK(ui_language_ru==lang);
    old_buttons=0; // release
    int selected=menu_selection;
    press(PAD_R1); CHECK(about_open && menu_open);
    int mode=video_mode_index;
    press(PAD_TRIANGLE);press(PAD_CROSS);press(PAD_L1);press(PAD_RIGHT);press(PAD_UP);
    CHECK(about_open && menu_selection==selected && video_mode_index==mode && ui_language_ru==lang);
    press(PAD_CIRCLE); CHECK(!about_open && menu_open && menu_selection==selected);
    press(PAD_R1); CHECK(about_open);press(PAD_SQUARE);CHECK(!about_open && menu_open);
    press(PAD_L1); CHECK(ui_language_ru==!lang);
    for(int cat=0;cat<CATEGORY_COUNT;++cat) {
        CHECK(patterns[menu_selection].category==cat);
        int start=menu_selection, count=0;
        do { press(PAD_DOWN);++count; CHECK(patterns[menu_selection].category==cat); } while(menu_selection!=start && count<=PATTERN_COUNT);
        int expected=0;
        for(int i=0;i<PATTERN_COUNT;++i) expected+=patterns[i].category==cat;
        CHECK(count==expected);
        press(PAD_RIGHT);
    }
    CHECK(menu_selection==PATTERN_GEOMETRY);
    press(PAD_CROSS); CHECK(!menu_open && pattern==PATTERN_GEOMETRY);
    // L1/R1 outside menu remain original per-pattern controls.
    select_pattern(PATTERN_COLOR_BARS);press(PAD_R1);CHECK(color_bars_smpte);
    press(PAD_UP);CHECK(color_bars_full_amplitude);press(PAD_CIRCLE);CHECK(!color_bars_smpte&&!color_bars_full_amplitude);
    select_pattern(PATTERN_PLUGE);press(PAD_R1);CHECK(ire_index==1);press(PAD_L1);CHECK(!ire_index);
    select_pattern(PATTERN_SCROLL_GRID);press(PAD_R1);CHECK(scroll_vertical);press(PAD_L1);CHECK(!scroll_vertical);
    select_pattern(PATTERN_DROP_SHADOW);press(PAD_R1);CHECK(shadow_flat_background);press(PAD_L1);CHECK(!shadow_flat_background);
    select_pattern(PATTERN_FRAME_TIMER);press(PAD_R1);CHECK(timer_camera);press(PAD_L1);CHECK(!timer_camera);
    select_pattern(PATTERN_AUDIO_TEST);audio_channel=AUDIO_MONO;press(PAD_R1);CHECK(audio_channel==AUDIO_PHASE);
    press(PAD_L1);CHECK(audio_channel==AUDIO_MONO);press(PAD_START);CHECK(audio_enabled && init_calls==1);
    press(PAD_SQUARE);CHECK(menu_open && !audio_enabled && stops>0);press(PAD_CIRCLE);
    // Flicker warning cannot be bypassed via language or about controls.
    flicker_acknowledged=0;select_pattern(PATTERN_DROP_SHADOW);press(PAD_RIGHT);
    CHECK(flicker_warning && pattern==PATTERN_DROP_SHADOW);
    press(PAD_R1);press(PAD_L1);CHECK(flicker_warning && !about_open);
    press(PAD_CIRCLE);CHECK(!flicker_warning && pattern==PATTERN_DROP_SHADOW);
    press(PAD_RIGHT);press(PAD_CROSS);CHECK(!flicker_warning && pattern==PATTERN_FLICKER && flicker_acknowledged);
    press(PAD_START);CHECK(animation_paused);press(PAD_START);CHECK(!animation_paused);
    // Automatic rollback and manual confirmation for every transition.
    select_pattern(PATTERN_GEOMETRY);
    for(int m=0;m<VIDEO_MODE_COUNT;++m) {
        apply_video_mode(m);previous_video_mode=m;
        press(PAD_TRIANGLE);int next=(m+1)%VIDEO_MODE_COUNT;
        CHECK(video_mode_index==next && previous_video_mode==m && mode_confirm_frames==video_modes[next].refresh_hz*MODE_CONFIRM_SECONDS);
        int n=mode_confirm_frames, lang_before=ui_language_ru;
        press(PAD_L1);press(PAD_R1);CHECK(mode_confirm_frames==n && ui_language_ru==lang_before && !about_open);
        for(int f=0;f<n-1;++f) {++vsync_count;advance_frame();}
        CHECK(mode_confirm_frames==1 && video_mode_index==next);
        ++vsync_count;advance_frame();CHECK(mode_confirm_frames==0 && video_mode_index==m);
        press(PAD_TRIANGLE);press(PAD_CIRCLE);CHECK(video_mode_index==m && !mode_confirm_frames);
        press(PAD_TRIANGLE);press(PAD_CROSS);CHECK(video_mode_index==next && !mode_confirm_frames);
        CHECK(!audio_enabled);
    }
    show_help=1;press(PAD_SELECT);CHECK(!show_help);press(PAD_SELECT);CHECK(show_help);
}

static void test_language_invariant_patterns(void)
{
    static unsigned char expected[sizeof framebuffer];
    int const old_help = show_help;
    show_help=0;menu_open=about_open=flicker_warning=0;mode_confirm_frames=0;
    for(int m=0;m<VIDEO_MODE_COUNT;++m) {
        apply_video_mode(m);
        const size_t size=(size_t)gs->Width*gs->Height*3;
        for(int p=PATTERN_GEOMETRY;p<=PATTERN_BLUE;++p) {
            pattern=p;reset_pattern_setting();
            ui_language_ru=0;draw_frame();memcpy(expected,framebuffer,size);
            ui_language_ru=1;draw_frame();
            CHECK(!memcmp(expected,framebuffer,size));
        }
    }
    show_help=old_help;
}

static void test_render(const char *dir)
{
    static const char *pattern_ids[]={"geometry","overscan","pluge","color-bars","checker","convergence",
        "sharpness","color-bleed","white","gray","red","green","blue","scroll-grid","drop-shadow",
        "flicker","frame-timer","audio","av-sync"};
    for (int m=0;m<VIDEO_MODE_COUNT;++m) {
        apply_video_mode(m);previous_video_mode=m;mode_confirm_frames=0;
        for(int lang=0;lang<2;++lang) {
            ui_language_ru=lang;menu_open=about_open=flicker_warning=0;show_help=1;animation_paused=0;
            for(int i=0;i<PATTERN_COUNT;++i) {
                pattern=i;pattern_frame=37;timer_missed=123;vsync_handler_id=1;audio_status=1;
                reset_pattern_setting();
                // Extreme parameter values and each alternate display state.
                if (i==PATTERN_PLUGE) {pluge_wide=1;draw_frame();ire_index=11;draw_frame();ire_index=0;}
                if (i==PATTERN_COLOR_BARS) {color_bars_smpte=1;color_bars_full_amplitude=1;draw_frame();}
                if (i==PATTERN_CHECKER) for(int j=0;j<6;++j) {checker_index=j;draw_frame();}
                if (i==PATTERN_CONVERGENCE) {convergence_spacing=CONVERGENCE_MIN_SPACING;draw_frame();convergence_spacing=CONVERGENCE_MAX_SPACING;}
                if (is_full_field(i)) {field_levels[i-FIRST_FULL_FIELD]=0;draw_frame();field_levels[i-FIRST_FULL_FIELD]=255;}
                if (i==PATTERN_SCROLL_GRID) for(int j=0;j<6;++j) {scroll_speed_index=j;scroll_vertical=j&1;draw_frame();}
                if (i==PATTERN_DROP_SHADOW) for(int j=0;j<3;++j) {shadow_speed_index=j;shadow_flat_background=j&1;draw_frame();}
                if (i==PATTERN_FLICKER) for(int j=0;j<4;++j) {flicker_period_index=j;draw_frame();}
                if (i==PATTERN_FRAME_TIMER) {pattern_frame=99999;timer_missed=99999;timer_camera=1;draw_frame();timer_camera=0;draw_frame();vsync_handler_id=-1;draw_frame();vsync_handler_id=1;}
                if (i==PATTERN_AUDIO_TEST) {for(int j=0;j<AUDIO_CHANNEL_COUNT;++j) {audio_channel=j;audio_frequency_index=j;draw_frame();} audio_status=-1;draw_frame();audio_status=1;audio_channel=AUDIO_MONO;}
                if (i==PATTERN_AV_SYNC) {audio_status=-1;draw_frame();audio_status=1;audio_enabled=1;pattern_frame=0;av_last_cycle=~0u;draw_frame();CHECK(!av_pulse_pending);audio_enabled=0;}
                draw_frame();CHECK(!bounds_errors && !glyph_errors);
                if(m==2) capture(dir,pattern_ids[i],lang,m);
                if(patterns[i].animated) {animation_paused=1;draw_frame();animation_paused=0;}
                show_help=0;draw_frame();show_help=1;
            }
            pattern=PATTERN_GEOMETRY;menu_open=1;
            for(int i=0;i<PATTERN_COUNT;++i) {
                menu_selection=i;draw_frame();CHECK(!bounds_errors && !glyph_errors);
                if(i==PATTERN_COLOR_BARS) capture(dir,"menu",lang,m);
            }
            about_open=1;draw_frame();capture(dir,"about",lang,m);about_open=menu_open=0;
            flicker_warning=1;draw_frame();capture(dir,"flicker-warning",lang,m);flicker_warning=0;
            mode_confirm_frames=video_modes[m].refresh_hz*10;draw_frame();capture(dir,"mode-warning",lang,m);mode_confirm_frames=0;
            draw_exit_status("STOPPING AUDIO");draw_exit_status("REMOVING VSYNC HANDLER");
            draw_exit_status("CLOSING CONTROLLER");draw_exit_status("RETURNING TO SYSTEM");
            CHECK(!bounds_errors && !glyph_errors);
        }
    }
}

int main(int argc,char **argv)
{
    test_font();
    video_mode_index=2;init_video();
    test_controls();
    test_language_invariant_patterns();
    test_render(argc>1?argv[1]:NULL);
    gsKit_deinit_global(gs);
    printf("PASS %d assertions, %d rendered text calls, %d out of bounds, %d missing glyphs\n",cases,text_count,bounds_errors,glyph_errors);
    return 0;
}
