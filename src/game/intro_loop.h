#pragma once

// The "SCP done" screen and the intro sequence of game.bb:742-801 as a state machine (M5 step 5.4). The original draws
// with Cls / DrawImage / Flip and waits with `Delay` and `While` loops inside the program, before the first tick
// (plan section 5, "Blocking sequences"); here every wait is a return to the caller, who lets the Delay's time pass
// (the run's clock, game/run.cpp) and calls again. The commands, their order and the Delays are the original's; the
// proof is tests/test_events_54.py against the original text run by tests/bb_interp.py.
//
// A function template over a Host (like player_loop.h): game::Run instantiates it with game::IntroHost
// (game/intro_host.h), the test with a recording host. The Host interface:
//   void Cls()   void Flip()   void Delay(int ms)   void DrawDone(int x, int y)   void DrawIntroImage(int index, int x,
//   int y) int  DoneWidth() / DoneHeight() / IntroWidth(int index) / IntroHeight(int index)   int GraphicsWidth() /
//   GraphicsHeight() bool KeyHit57()      KeyHit(57): the enter button went down (the host's rule, D-142 item 9)
//   ChannelId PlaySound(SoundId)   bool ChannelPlaying(ChannelId)

#include "game/sound_ids.h"
#include "game/state.h"

namespace game {

struct IntroState {
    int pc = 0;       // where the original's text is (the case of IntroStep)
    int i = 0;        // the i of the two `For i = 0 To 4` loops
    bool temp = true; // `temp` of the wait for the key (751-755)
    bool playIntro =
        false; // 761: PlayState = GAME_SOLO And skipintro = False And area <> "The Second" And sector <> "Lower"
    bool done = false;
};

// One call runs the original's statements up to its next `Delay` (which it passes to the host; the caller waits that
// long before the next call) or to the end. True when the screen and the sequence are over.
template <class H> bool IntroStep(IntroState &st, GameState &s, H &h, const Sounds &snd) {
    const int gw = h.GraphicsWidth();
    const int gh = h.GraphicsHeight();
    for (;;) {
        switch (st.pc) {
        case 0: // 743
            h.Delay(50);
            st.pc = 1;
            return false;
        case 1: // 745-749 Cls : DrawImage(tempImg, ...) : Flip : FreeImage tempImg
            h.Cls();
            h.DrawDone(gw / 2 - h.DoneWidth() / 2, gh / 2 - h.DoneHeight() / 2);
            h.Flip();
            st.temp = true; // 751
            st.pc = 2;
            break;
        case 2: // 752 While temp
            if (!st.temp) {
                st.pc = 3;
                break;
            }
            if (h.KeyHit57()) { // 753 If KeyHit(57) Or PlayState <> GAME_SOLO Then temp = False (solo: the second
                                // operand is 0)
                st.temp = false;
            }
            h.Delay(30);  // 754
            return false; // 755 Wend: the next call tests `temp` again
        case 3:           // 756-757
            h.Cls();
            h.Flip();
            st.pc = st.playIntro ? 4 : 99; // 761
            break;
        case 4: // 763
            h.Delay(1500);
            st.i = 0;
            st.pc = 5;
            return false;
        case 5: // 767-772 For i = 0 To 4: Cls : DrawImage(introimg(4-i), ...) : Flip : Delay 70
            if (st.i > 4) {
                st.pc = 6;
                break;
            }
            h.Cls();
            h.DrawIntroImage(4 - st.i, gw / 2 - h.IntroWidth(4 - st.i) / 2,
                             gh / 2 - h.IntroHeight(4 - st.i) / 2); // 769
            h.Flip();                                               // 770
            ++st.i;
            h.Delay(70); // 771
            return false;
        case 6: // 774
            s.SoundChannel = h.PlaySound(snd.intro1SFX);
            st.pc = 7;
            break;
        case 7: // 775-777 While ChannelPlaying(SoundChannel) : Delay 30 : Wend
            if (h.ChannelPlaying(s.SoundChannel)) {
                h.Delay(30);
                return false;
            }
            st.i = 0;
            st.pc = 8;
            break;
        case 8: // 779-784 For i = 0 To 4: Cls : DrawImage(introimg(i), ...) : Flip : Delay 80
            if (st.i > 4) {
                st.pc = 9;
                break;
            }
            h.Cls();
            // 781: DEVIATION(D-184, OB-013): the original centres introimg(i) by the size of introimg(4-i); we take the
            // size of the picture that is drawn. The shipped five have one size, so nothing changes on screen.
            h.DrawIntroImage(st.i, gw / 2 - h.IntroWidth(st.i) / 2, gh / 2 - h.IntroHeight(st.i) / 2);
            h.Flip(); // 782
            ++st.i;
            h.Delay(80); // 783
            return false;
        case 9: // 786-792 For i...: FreeImage introimg(i) : Next, Cls : Flip, Delay 200
            h.Cls();
            h.Flip();
            h.Delay(200);
            st.pc = 10;
            return false;
        case 10: // 794
            s.SoundChannel = h.PlaySound(snd.intro2SFX);
            st.pc = 11;
            break;
        case 11: // 795-797
            if (h.ChannelPlaying(s.SoundChannel)) {
                h.Delay(30);
                return false;
            }
            st.pc = 99;
            break;
        default: // 799 EndIf
            st.done = true;
            return true;
        }
    }
}

} // namespace game
