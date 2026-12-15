#pragma once

#include <array>

namespace harmonicthread {
enum class VoicingKind {
    classic, piano, detunedPiano, tine, reedKeys, quill, nylon, steel, pickup, drive,
    bass, slap, drawbars, pipes, freeReed, bow, ensemble, brass, mutedBrass, saxophone,
    doubleReed, clarinet, flute, airJet, bottle, openVowel, roundVowel, pulse, saw,
    woodenBar, metalBar, bell, skin, breath, metalNoise, mechanical,
    chime, organPercussion, tremoloBow, fifthStack, noise, whistle, buzzyReed, horn
};

struct SpectralMode {
    float ratio = 0, level = 0, decay = 0;
};

struct Voicing {
    const char* name;
    float fundamental;
    std::array<SpectralMode, 4> partials;
    float air = 0, transient = 0, transientDecay = 0;
    float tremolo = 0, tremoloRate = 0;
};

inline constexpr std::array voicings {
    Voicing{"Classic",          1.f,  {}},
    Voicing{"Piano strings",    .94f, {{{2.002f, .54f, .7f}, {3.011f, .37f, 1.7f}, {4.032f, .24f, 3.8f}, {6.109f, .16f, 9.f}}}, .01f, .13f, 95.f},
    Voicing{"Detuned strings",  .72f, {{{1.006f, .28f, .3f}, {2.005f, .56f, 1.2f}, {3.022f, .31f, 2.f}, {5.066f, .26f, 6.f}}}, .01f, .10f, 75.f},
    Voicing{"Electric tines",  1.02f, {{{1.997f, .13f, 1.7f}, {3.989f, .16f, 5.f}, {6.97f, .37f, 12.f}, {9.13f, .14f, 22.f}}}, 0, .07f, 80.f},
    Voicing{"Electric reeds",   .85f, {{{2.f, .46f, 1.2f}, {3.f, .32f, 3.4f}, {5.f, .20f, 5.8f}, {7.f, .22f, 11.f}}}, 0, .05f, 66.f},
    Voicing{"Quill pluck",      .63f, {{{2.009f, .51f, 1.7f}, {3.04f, .38f, 2.8f}, {5.11f, .52f, 5.1f}, {8.07f, .30f, 14.f}}}, .01f, .17f, 104.f},
    Voicing{"Nylon strings",    .92f, {{{2.002f, .48f, 1.5f}, {3.019f, .17f, 3.6f}, {4.036f, .16f, 6.f}, {5.97f, .09f, 14.f}}}, .01f, .08f, 79.f},
    Voicing{"Steel strings",    .77f, {{{2.011f, .33f, 1.f}, {3.021f, .50f, 2.f}, {4.064f, .19f, 4.f}, {7.09f, .26f, 6.7f}}}, .01f, .30f, 105.f},
    Voicing{"Electric pickup", .92f, {{{2.f, .23f, .8f}, {3.f, .18f, 1.7f}, {4.012f, .28f, 3.f}, {6.037f, -.20f, 4.f}}}, 0, .16f, 83.f},
    Voicing{"Driven strings",  .63f, {{{2.f, .59f, .1f}, {3.f, .54f, .15f}, {6.f, -.37f, .7f}, {9.f, .28f, 2.f}}}, .026f, .16f, 72.f},
    Voicing{"Bass strings",   1.05f, {{{2.f, .34f, 1.6f}, {3.001f, .30f, 3.f}, {4.02f, .17f, 5.f}, {6.98f, .09f, 11.f}}}, 0, .14f, 74.f},
    Voicing{"Slapped strings", .90f, {{{2.013f, .53f, .9f}, {3.033f, .52f, 3.5f}, {5.072f, .36f, 12.f}, {9.26f, .32f, 20.f}}}, .01f, .46f, 64.f},
    Voicing{"Drawbars",       1.02f, {{{.5f, .38f, 0}, {1.5f, .22f, 0}, {2.f, .44f, 0}, {4.f, .29f, .1f}}}, 0, .10f, 150.f},
    Voicing{"Organ pipes",    1.03f, {{{.5f, .46f, 0}, {2.f, .24f, 0}, {4.f, .18f, 0}, {6.f, .12f, 0}}}, .02f, .03f, 19.f},
    Voicing{"Free reeds",      .79f, {{{.998f, .21f, 0}, {2.f, .51f, 0}, {5.f, .39f, 0}, {8.f, .24f, 0}}}, .06f, .06f, 28.f},
    Voicing{"Bowed strings",   .72f, {{{2.f, .60f, .08f}, {3.f, .35f, .1f}, {5.f, .40f, .15f}, {7.f, .29f, .45f}}}, .09f, .18f, 32.f},
    Voicing{"String ensemble", .63f, {{{.997f, .29f, 0}, {1.004f, .27f, 0}, {2.005f, .35f, .1f}, {4.01f, .31f, .2f}}}, .06f, .13f, 24.f},
    Voicing{"Open brass",      .65f, {{{2.f, .63f, 0}, {3.f, .53f, .06f}, {4.f, .36f, .16f}, {6.f, .26f, .55f}}}, .045f, .13f, 30.f},
    Voicing{"Muted brass",     .49f, {{{2.f, .54f, .02f}, {4.f, .63f, .07f}, {6.f, .40f, .1f}, {9.f, .19f, .4f}}}, .09f, .12f, 30.f},
    Voicing{"Saxophone reed",  .79f, {{{2.f, .64f, .02f}, {3.f, .29f, .11f}, {4.f, .29f, .22f}, {6.f, .21f, .8f}}}, .09f, .26f, 31.f},
    Voicing{"Double reed",     .64f, {{{2.f, .67f, .02f}, {3.f, .53f, .07f}, {5.f, .34f, .19f}, {7.f, .28f, .45f}}}, .045f, .15f, 44.f},
    Voicing{"Clarinet bore",  1.04f, {{{3.f, .43f, .12f}, {5.f, .24f, .12f}, {7.f, .14f, .18f}, {9.f, .09f, .24f}}}, .04f, .08f, 37.f},
    Voicing{"Flute jet",      1.04f, {{{2.f, .23f, .38f}, {3.f, .04f, .20f}, {4.f, .09f, 3.8f}, {6.f, .04f, 8.f}}}, .10f, .22f, 32.f},
    Voicing{"Breathy pipe",    .82f, {{{2.f, .13f, 1.f}, {3.f, .25f, .14f}, {4.f, .07f, 3.f}, {5.f, .16f, 1.f}}}, .26f, .39f, 23.f},
    Voicing{"Bottle resonance", .98f, {{{2.37f, .14f, 12.f}, {4.13f, .095f, 19.f}, {5.61f, .08f, 22.f}, {7.24f, .04f, 34.f}}}, .37f, .38f, 34.f},
    Voicing{"Open vowel",      .58f, {{{2.f, .62f, .05f}, {3.f, .65f, .12f}, {4.f, .27f, .3f}, {7.f, .17f, .45f}}}, .09f, .10f, 22.f},
    Voicing{"Round vowel",     .94f, {{{2.f, .48f, .03f}, {3.f, .20f, .18f}, {4.f, .09f, .2f}, {6.f, .12f, .6f}}}, .08f, .10f, 22.f},
    Voicing{"Pulse wave",      .91f, {{{3.f, .36f, 0}, {5.f, .22f, 0}, {7.f, .16f, 0}, {9.f, .11f, 0}}}},
    Voicing{"Saw wave",        .87f, {{{2.f, -.48f, 0}, {3.f, .33f, 0}, {4.f, -.27f, 0}, {6.f, -.16f, 0}}}},
    Voicing{"Wooden bar",      .99f, {{{3.96f, .39f, 12.f}, {8.93f, .22f, 21.f}, {13.99f, .11f, 33.f}, {19.64f, .06f, 48.f}}}, .015f, .27f, 116.f},
    Voicing{"Metal bar",      1.02f, {{{3.997f, .45f, 3.3f}, {8.98f, .29f, 8.f}, {14.85f, .14f, 15.f}, {19.28f, .07f, 23.f}}}, .014f, .11f, 77.f, .32f, 4.4f},
    Voicing{"Bell modes",      .67f, {{{1.487f, .23f, .7f}, {2.009f, .39f, 1.1f}, {2.76f, .41f, 2.3f}, {5.34f, .26f, 4.4f}}}, .013f, .08f, 80.f},
    Voicing{"Drum membrane",   .75f, {{{1.594f, .35f, 4.2f}, {2.136f, .28f, 7.f}, {2.92f, .25f, 9.f}, {4.06f, .15f, 15.f}}}, .1f, .50f, 75.f},
    Voicing{"Breath",          .11f, {{{2.013f, .07f, .2f}, {3.02f, .05f, .6f}}}, .90f, .42f, 21.f},
    Voicing{"Metal noise",     .10f, {{{2.77f, .22f, 1.f}, {5.39f, .25f, 1.1f}, {9.34f, .15f, 1.2f}, {13.09f, .1f, .9f}}}, 1.4f, .22f, 15.f},
    Voicing{"Mechanical pulse", .60f, {{{.501f, .36f, .4f}, {1.147f, .3f, .8f}, {2.46f, .24f, 2.f}, {5.41f, .09f, 3.f}}}, .39f, .15f, 17.f, .56f, 13.f},
    Voicing{"Chime",           .79f, {{{2.11f, .26f, 2.5f}, {4.16f, .46f, 4.6f}, {6.51f, .23f, 7.f}, {9.24f, .19f, 10.f}}}, .015f, .13f, 92.f},
    Voicing{"Organ percussion", .93f, {{{.5f, .26f, 0}, {2.f, .40f, 0}, {3.f, .55f, 13.f}, {5.f, .22f, 23.f}}}, 0, .10f, 102.f},
    Voicing{"Tremolo strings",  .71f, {{{.997f, .22f, 0}, {2.f, .54f, .1f}, {3.f, .31f, .2f}, {6.f, .29f, .8f}}}, .14f, .12f, 34.f, .68f, 8.2f},
    Voicing{"Fifth and octave", .84f, {{{.5f, .27f, 0}, {1.5f, .62f, 0}, {3.f, .30f, .04f}, {4.5f, .20f, .12f}}}},
    Voicing{"Noise wash",      .025f, {}, 1.56f, .28f, 15.f},
    Voicing{"Whistle",        1.02f, {{{2.f, .025f, 1.2f}, {3.f, .018f, 1.f}}}, .018f, .075f, 33.f},
    Voicing{"Buzzy reed",       .45f, {{{2.f, .64f, .03f}, {4.f, .55f, .05f}, {5.f, .38f, .16f}, {9.f, .23f, .35f}}}, .11f, .23f, 32.f},
    Voicing{"Horn bell",       1.02f, {{{2.f, .47f, .04f}, {3.f, .25f, .13f}, {4.f, .15f, .35f}, {6.f, .095f, 1.8f}}}, .027f, .07f, 33.f},
};

static_assert(voicings.size() == static_cast<std::size_t>(VoicingKind::horn) + 1);
}
