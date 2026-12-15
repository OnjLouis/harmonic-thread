#pragma once

#include "FactoryPresets.h"

namespace harmonicthread {
constexpr Program gm(const char* name, VoicingKind model, float blend, float attackMs, float decayRate, float releaseMs,
                     float octave, float thirdGain, float fifthGain, float phaseAmount,
                     float lowPass, float noise, float sub, float levelDb, float intrinsicVibrato = 0) {
    return {name, voiced(patch(singKeys, {{output, levelDb}, {attack, attackMs}, {decay, decayRate}, {release, releaseMs},
        {second, octave}, {third, thirdGain}, {fifth, fifthGain}, {phaseDepth, phaseAmount},
        {cutoff, lowPass}, {airLevel, noise}, {subLevel, sub}, {vibratoDepth, intrinsicVibrato},
        {velocityColour, 30}, {harmonicDecay, std::min(4.f, .55f * decayRate)},
        {keyTrack, lowPass < 7500 ? 28.f : 10.f}}), model, blend)};
}

inline constexpr std::array gmPrograms {
    // Programs 1–8.
    gm("Acoustic Grand Piano", VoicingKind::piano, 92, 2.2f, 3.6f, 108, 46, 31, 14, .45f, 9200, 2, 0, -23),
    gm("Bright Acoustic Piano", VoicingKind::piano, 65, 1.5f, 4.4f, 88, 59, 35, 21, .81f, 12800, 3, 0, -25),
    gm("Electric Grand Piano", VoicingKind::detunedPiano, 86, 1.45f, 2.6f, 105, 69, 36, 22, .72f, 9400, 2, 0, -25),
    gm("Honky-tonk Piano", VoicingKind::detunedPiano, 96, 2.2f, 4, 93, 67, 41, 28, .92f, 8500, 2, 0, -26),
    gm("Electric Piano 1", VoicingKind::tine, 94, 1.7f, 1.65f, 91, 24, 19, 26, 1.45f, 5200, 0, 0, -21),
    gm("Electric Piano 2", VoicingKind::reedKeys, 85, 1.25f, 2.1f, 77, 53, 13, 31, 2.25f, 8200, 0, 0, -24),
    gm("Harpsichord", VoicingKind::quill, 94, .45f, 5.9f, 35, 86, 74, 52, .32f, 12600, 5, 0, -27),
    gm("Clavinet", VoicingKind::pickup, 79, .85f, 5.5f, 39, 95, 45, 41, 1.5f, 7200, 4, 0, -27),
    // Programs 9–16.
    gm("Celesta", VoicingKind::chime, 53, .16f, 3.8f, 128, 12, 22, 32, .21f, 6750, 1, 0, -23),
    gm("Glockenspiel", VoicingKind::chime, 97, .1f, 2.25f, 310, 9, 27, 100, .15f, 14000, 0, 0, -26),
    gm("Music Box", VoicingKind::tine, 81, .15f, 5.6f, 152, 17, 28, 58, .2f, 9900, 0, 0, -25),
    gm("Vibraphone", VoicingKind::metalBar, 92, .17f, 1.05f, 184, 12, 12, 29, .28f, 6900, 0, 0, -22),
    gm("Marimba", VoicingKind::woodenBar, 94, .13f, 6.1f, 62, 19, 7, 4, .12f, 3400, 3, 0, -21),
    gm("Xylophone", VoicingKind::woodenBar, 67, .1f, 9.2f, 42, 63, 32, 9, .25f, 9200, 6, 0, -24),
    gm("Tubular Bells", VoicingKind::bell, 93, .16f, 1.4f, 445, 29, 71, 89, .81f, 12000, 2, 0, -26),
    gm("Dulcimer", VoicingKind::steel, 70, .14f, 4.6f, 123, 75, 57, 44, 1.16f, 11400, 3, 0, -26),
    // Programs 17–24.
    gm("Drawbar Organ", VoicingKind::drawbars, 90, 1.9f, 0, 42, 62, 67, 37, 0, 8300, 0, 50, -24),
    gm("Percussive Organ", VoicingKind::organPercussion, 95, .8f, 0, 32, 52, 38, 68, .31f, 9800, 0, 24, -25),
    gm("Rock Organ", VoicingKind::drawbars, 63, 1.35f, 0, 45, 84, 73, 66, .78f, 10500, 1, 45, -28),
    gm("Church Organ", VoicingKind::pipes, 93, 9, 0, 142, 43, 30, 47, 0, 6350, 0, 51, -27),
    gm("Reed Organ", VoicingKind::freeReed, 64, 4.5f, 0, 67, 38, 72, 29, .68f, 4900, 11, 12, -25),
    gm("Accordion", VoicingKind::freeReed, 89, 9, 0, 67, 72, 56, 23, .65f, 6050, 7, 0, -26),
    gm("Harmonica", VoicingKind::airJet, 43, 8, 0, 55, 60, 56, 21, 1.01f, 5150, 15, 0, -25),
    gm("Tango Accordion", VoicingKind::freeReed, 73, 6.5f, 0, 62, 85, 69, 37, .95f, 6200, 9, 7, -27),
    // Programs 25–32.
    gm("Acoustic Guitar Nylon", VoicingKind::nylon, 95, .95f, 3.55f, 70, 34, 20, 12, .29f, 3750, 3, 0, -22),
    gm("Acoustic Guitar Steel", VoicingKind::steel, 96, .6f, 4.2f, 78, 64, 40, 35, .9f, 9200, 8, 0, -25),
    gm("Electric Guitar Jazz", VoicingKind::pickup, 89, 1.45f, 2.15f, 81, 29, 17, 8, .42f, 3050, 1, 2, -21),
    gm("Electric Guitar Clean", VoicingKind::pickup, 67, .9f, 2.7f, 66, 58, 23, 22, .56f, 6300, 3, 0, -24),
    gm("Electric Guitar Muted", VoicingKind::pickup, 96, .55f, 14.2f, 26, 63, 32, 14, 1.15f, 3300, 10, 0, -24),
    gm("Overdriven Guitar", VoicingKind::drive, 68, 1.8f, .48f, 71, 76, 82, 48, 1.94f, 5850, 4, 9, -26),
    gm("Distortion Guitar", VoicingKind::drive, 94, 1.5f, .29f, 69, 94, 92, 85, 2.55f, 5380, 7, 10, -29),
    gm("Guitar Harmonics", VoicingKind::chime, 48, .45f, 3.6f, 124, 78, 22, 62, .24f, 9700, 2, 0, -25),
    // Programs 33–40.
    gm("Acoustic Bass", VoicingKind::bass, 78, 1.9f, 2.4f, 67, 29, 16, 7, .33f, 2450, 3, 26, -20),
    gm("Electric Bass Finger", VoicingKind::bass, 95, 1.6f, 1.8f, 59, 37, 19, 12, .46f, 3180, 2, 33, -22),
    gm("Electric Bass Pick", VoicingKind::pickup, 72, .8f, 2.35f, 51, 66, 31, 21, .87f, 5200, 8, 24, -23),
    gm("Fretless Bass", VoicingKind::bass, 64, 5.1f, 1.1f, 78, 31, 32, 12, .65f, 2650, 2, 34, -22),
    gm("Slap Bass 1", VoicingKind::slap, 88, .45f, 4.1f, 49, 87, 55, 32, 1.24f, 5850, 12, 15, -20),
    gm("Slap Bass 2", VoicingKind::slap, 96, .55f, 5.2f, 47, 67, 82, 49, 1.61f, 6810, 15, 11, -21),
    gm("Synth Bass 1", VoicingKind::saw, 79, 1.1f, .42f, 59, 58, 38, 24, 1.6f, 2600, 0, 62, -24),
    gm("Synth Bass 2", VoicingKind::pulse, 85, 2.1f, .32f, 73, 19, 65, 42, .8f, 3500, 0, 72, -24),
    // Programs 41–48.
    gm("Violin", VoicingKind::bow, 87, 27, 0, 91, 69, 43, 37, 1.08f, 6800, 9, 0, -24),
    gm("Viola", VoicingKind::bow, 66, 33, 0, 102, 66, 52, 26, .71f, 5150, 10, 0, -25),
    gm("Cello", VoicingKind::bow, 62, 38, 0, 115, 54, 35, 29, .56f, 4160, 11, 12, -24),
    gm("Contrabass", VoicingKind::ensemble, 47, 46, 0, 124, 34, 25, 14, .39f, 3010, 8, 35, -24),
    gm("Tremolo Strings", VoicingKind::tremoloBow, 94, 29, .1f, 179, 66, 37, 37, 1.53f, 6400, 9, 0, -26),
    gm("Pizzicato Strings", VoicingKind::nylon, 66, 1.5f, 7.8f, 88, 38, 23, 14, .18f, 5100, 3, 0, -22),
    gm("Orchestral Harp", VoicingKind::steel, 67, 1.2f, 2.9f, 176, 53, 27, 22, .27f, 8550, 2, 0, -24),
    gm("Timpani", VoicingKind::skin, 93, .19f, 3.3f, 237, 25, 47, 11, .31f, 3200, 21, 17, -25),
    // Programs 49–56.
    gm("String Ensemble 1", VoicingKind::ensemble, 72, 46, 0, 221, 57, 53, 35, .91f, 6150, 10, 8, -26),
    gm("String Ensemble 2", VoicingKind::ensemble, 96, 148, 0, 405, 57, 46, 32, .73f, 5280, 9, 4, -26),
    gm("Synth Strings 1", VoicingKind::saw, 67, 53, 0, 206, 88, 53, 42, 1.81f, 8650, 3, 8, -28),
    gm("Synth Strings 2", VoicingKind::pulse, 57, 103, 0, 283, 61, 71, 48, 1.41f, 6120, 5, 10, -27),
    gm("Choir Aahs", VoicingKind::openVowel, 94, 94, 0, 254, 46, 65, 18, .55f, 3270, 18, 4, -25),
    gm("Voice Oohs", VoicingKind::roundVowel, 93, 76, 0, 228, 22, 42, 12, .39f, 2460, 15, 1, -24),
    gm("Synth Voice", VoicingKind::pulse, 43, 61, .03f, 285, 63, 73, 34, 1.48f, 3780, 11, 5, -26),
    gm("Orchestra Hit", VoicingKind::drive, 53, 1.1f, 5.3f, 123, 88, 63, 61, 2.25f, 6800, 17, 22, -27),
    // Programs 57–64.
    gm("Trumpet", VoicingKind::brass, 92, 9, 0, 59, 84, 68, 41, 1.41f, 7000, 6, 0, -26),
    gm("Trombone", VoicingKind::brass, 67, 15, 0, 77, 65, 62, 42, 1.22f, 5830, 7, 9, -25),
    gm("Tuba", VoicingKind::pipes, 68, 22, 0, 91, 57, 46, 22, .61f, 3290, 5, 25, -24),
    gm("Muted Trumpet", VoicingKind::mutedBrass, 93, 8, 0, 55, 92, 43, 48, 1.78f, 5420, 11, 0, -27),
    gm("French Horn", VoicingKind::horn, 86, 31, 0, 109, 42, 47, 25, .61f, 3010, 6, 8, -24),
    gm("Brass Section", VoicingKind::brass, 75, 13, 0, 83, 81, 75, 47, 1.82f, 6870, 9, 10, -27),
    gm("Synth Brass 1", VoicingKind::saw, 81, 14, 0, 79, 92, 64, 35, 2.12f, 4930, 0, 12, -28),
    gm("Synth Brass 2", VoicingKind::mutedBrass, 66, 31, 0, 127, 71, 79, 45, 1.69f, 6170, 1, 18, -27),
    // Programs 65–72.
    gm("Soprano Sax", VoicingKind::saxophone, 95, 8, 0, 46, 83, 67, 54, 1.17f, 7240, 13, 0, -27),
    gm("Alto Sax", VoicingKind::saxophone, 76, 12, 0, 53, 62, 49, 34, .86f, 5430, 17, 0, -26),
    gm("Tenor Sax", VoicingKind::saxophone, 65, 16, 0, 66, 48, 62, 17, .72f, 3980, 23, 4, -25),
    gm("Baritone Sax", VoicingKind::saxophone, 53, 22, 0, 78, 43, 55, 11, .52f, 2980, 16, 19, -24),
    gm("Oboe", VoicingKind::doubleReed, 92, 8, 0, 42, 91, 56, 52, .37f, 6640, 10, 0, -27),
    gm("English Horn", VoicingKind::doubleReed, 57, 17, 0, 60, 79, 35, 14, .28f, 3740, 11, 0, -25),
    gm("Bassoon", VoicingKind::freeReed, 43, 15, 0, 55, 49, 29, 8, .46f, 2450, 8, 11, -24),
    gm("Clarinet", VoicingKind::clarinet, 96, 7, 0, 35, 5, 76, 41, .10f, 4520, 5, 0, -25),
    // Programs 73–80.
    gm("Piccolo", VoicingKind::flute, 77, 5, 0, 31, 28, 11, 10, .17f, 7480, 8, 0, -23),
    gm("Flute", VoicingKind::flute, 94, 11, 0, 54, 8, 6, 2, .12f, 4500, 14, 0, -20),
    gm("Recorder", VoicingKind::clarinet, 39, 5, 0, 29, 13, 24, 7, .12f, 5050, 3, 0, -21),
    gm("Pan Flute", VoicingKind::airJet, 87, 10, 0, 26, 11, 31, 5, .48f, 4750, 34, 0, -22),
    gm("Blown Bottle", VoicingKind::bottle, 95, 12, 0, 27, 6, 8, 2, .14f, 2120, 43, 0, -22),
    gm("Shakuhachi", VoicingKind::airJet, 69, 17, 0, 58, 41, 23, 9, 1.12f, 5060, 46, 0, -25),
    gm("Whistle", VoicingKind::whistle, 96, 6, 0, 34, 3, 1, 0, .03f, 6380, 0, 0, -23),
    gm("Ocarina", VoicingKind::bottle, 48, 12, 0, 38, 18, 9, 1, .10f, 2770, 4, 0, -21),
    // Programs 81–88.
    gm("Square Lead", VoicingKind::pulse, 98, 1.2f, 0, 63, 5, 91, 69, .12f, 8200, 0, 11, -25),
    gm("Saw Lead", VoicingKind::saw, 94, 1.7f, 0, 74, 95, 66, 51, 1.47f, 12400, 0, 10, -28),
    gm("Calliope Lead", VoicingKind::woodenBar, 56, 3.8f, .16f, 102, 61, 22, 42, .85f, 7800, 1, 5, -25),
    gm("Chiff Lead", VoicingKind::airJet, 77, 7, .1f, 96, 45, 39, 26, 1.31f, 6090, 23, 0, -24),
    gm("Charang Lead", VoicingKind::drive, 78, 1.5f, .19f, 82, 98, 76, 69, 2.52f, 8840, 2, 19, -29),
    gm("Voice Lead", VoicingKind::roundVowel, 68, 28, 0, 130, 49, 65, 20, .95f, 3670, 12, 1, -25),
    gm("Fifths Lead", VoicingKind::fifthStack, 96, 2, .08f, 89, 43, 41, 81, 1.72f, 9300, 1, 26, -27),
    gm("Bass and Lead", VoicingKind::fifthStack, 65, 1.8f, .09f, 72, 57, 42, 59, .86f, 7920, 2, 77, -27),
    // Programs 89–96.
    gm("New Age Pad", VoicingKind::chime, 56, 193, .1f, 480, 49, 32, 39, .77f, 6560, 4, 6, -25),
    gm("Warm Pad", VoicingKind::roundVowel, 40, 205, .025f, 672, 38, 26, 13, .38f, 3650, 2, 32, -23),
    gm("Polysynth Pad", VoicingKind::saw, 69, 141, .04f, 447, 86, 53, 28, 1.54f, 7280, 1, 26, -27),
    gm("Choir Pad", VoicingKind::openVowel, 61, 228, .05f, 662, 45, 71, 32, .66f, 4400, 16, 18, -25),
    gm("Bowed Pad", VoicingKind::ensemble, 85, 298, .035f, 727, 70, 51, 32, 1.2f, 5480, 18, 12, -26),
    gm("Metallic Pad", VoicingKind::bell, 74, 202, .12f, 608, 45, 67, 89, 1.86f, 8650, 5, 0, -28),
    gm("Halo Pad", VoicingKind::roundVowel, 68, 341, .06f, 844, 67, 35, 54, 1.17f, 6870, 11, 20, -27),
    gm("Sweep Pad", VoicingKind::saw, 85, 431, .08f, 864, 77, 67, 62, 2.48f, 5730, 11, 22, -28),
    // Programs 97–104.
    gm("Rain", VoicingKind::metalNoise, 66, 109, .38f, 540, 40, 63, 67, 2.04f, 6550, 53, 0, -26),
    gm("Soundtrack", VoicingKind::ensemble, 80, 202, .12f, 691, 56, 31, 67, 1.44f, 9230, 15, 13, -27),
    gm("Crystal", VoicingKind::bell, 80, 1.5f, 1.9f, 348, 30, 65, 87, .56f, 11400, 4, 0, -26),
    gm("Atmosphere", VoicingKind::breath, 62, 335, .1f, 883, 37, 47, 38, .97f, 5050, 48, 24, -26),
    gm("Brightness", VoicingKind::mutedBrass, 45, 19, .24f, 360, 93, 62, 78, 2.37f, 14500, 6, 7, -29),
    gm("Goblins", VoicingKind::mechanical, 65, 121, .5f, 653, 67, 69, 23, 2.74f, 3970, 35, 30, -27, 40),
    gm("Echoes", VoicingKind::airJet, 47, 256, .65f, 840, 39, 36, 51, 1.31f, 5830, 13, 14, -26, 18),
    gm("Sci-Fi", VoicingKind::metalNoise, 73, 119, .28f, 730, 79, 86, 94, 2.91f, 11200, 37, 9, -29, 50),
    // Programs 105–112.
    gm("Sitar", VoicingKind::quill, 88, .8f, 4, 113, 84, 44, 53, 1.42f, 7600, 4, 10, -26),
    gm("Banjo", VoicingKind::steel, 77, .52f, 7.5f, 71, 76, 62, 26, .67f, 8400, 5, 0, -26),
    gm("Shamisen", VoicingKind::quill, 58, .65f, 6.4f, 80, 68, 77, 33, .95f, 7480, 7, 0, -27),
    gm("Koto", VoicingKind::quill, 74, .42f, 4.9f, 114, 33, 43, 26, .49f, 7270, 4, 0, -25),
    gm("Kalimba", VoicingKind::tine, 84, .16f, 5.35f, 92, 24, 36, 27, .29f, 5030, 2, 0, -22),
    gm("Bag Pipe", VoicingKind::freeReed, 91, 16, 0, 103, 85, 82, 55, 1.62f, 4910, 12, 52, -27),
    gm("Fiddle", VoicingKind::bow, 72, 20, 0, 83, 69, 62, 48, 1.46f, 8190, 11, 0, -26),
    gm("Shanai", VoicingKind::buzzyReed, 89, 12, 0, 66, 96, 75, 37, 1.54f, 5160, 18, 0, -27),
    // Programs 113–120.
    gm("Tinkle Bell", VoicingKind::bell, 96, .13f, 3.95f, 218, 30, 64, 90, .46f, 12300, 2, 0, -27),
    gm("Agogo", VoicingKind::bell, 71, .1f, 5.9f, 151, 70, 72, 81, .79f, 9700, 4, 0, -28),
    gm("Steel Drums", VoicingKind::chime, 65, .14f, 4.7f, 153, 58, 45, 66, .58f, 8150, 7, 0, -26),
    gm("Woodblock", VoicingKind::woodenBar, 97, .1f, 17, 31, 51, 70, 41, .31f, 7600, 22, 0, -25),
    gm("Taiko Drum", VoicingKind::skin, 92, .13f, 5.6f, 182, 37, 17, 9, .32f, 2740, 33, 48, -25),
    gm("Melodic Tom", VoicingKind::skin, 71, .16f, 7.4f, 125, 27, 13, 15, .25f, 3070, 19, 39, -23),
    gm("Synth Drum", VoicingKind::pulse, 69, .2f, 8.4f, 107, 56, 46, 31, 2.14f, 5110, 14, 36, -25),
    gm("Reverse Cymbal", VoicingKind::metalNoise, 96, 498, .19f, 103, 32, 47, 74, 2.67f, 9580, 100, 0, -25),
    // Programs 121–128.
    gm("Guitar Fret Noise", VoicingKind::breath, 69, 4.5f, 9.2f, 53, 26, 37, 31, 1.08f, 7180, 86, 0, -26),
    gm("Breath Noise", VoicingKind::breath, 96, 12, 2.2f, 30, 6, 8, 3, .10f, 6210, 100, 0, -26),
    gm("Seashore", VoicingKind::noise, 91, 582, .22f, 873, 15, 28, 14, .32f, 1780, 100, 2, -25),
    gm("Bird Tweet", VoicingKind::airJet, 72, 9, 3.2f, 123, 23, 39, 29, 1.27f, 7800, 57, 0, -25, 74),
    gm("Telephone Ring", VoicingKind::mechanical, 73, 1.7f, .95f, 102, 80, 29, 83, .85f, 6310, 8, 22, -26, 12),
    gm("Helicopter", VoicingKind::mechanical, 92, 161, .19f, 476, 26, 51, 31, 2.27f, 1620, 94, 66, -28, 64),
    gm("Applause", VoicingKind::noise, 83, 177, .3f, 401, 6, 15, 8, 1.02f, 3800, 100, 0, -27),
    gm("Gunshot", VoicingKind::skin, 47, .22f, 18.5f, 76, 8, 29, 19, .12f, 6030, 100, 21, -25),
};

struct GmKit {
    int programNumber;
    Program program;
    float tone;
    float pitch;
    float decay;
};

inline constexpr std::array gmKits {
    GmKit{0, {"Standard", singKit}, 100, 0, 100},
    GmKit{8, {"Room", patch(singKit, {{spread, 70}, {drumDecay, 139}, {cymbalDecay, 132}, {output, -2}})}, 90, -1, 110},
    GmKit{16, {"Power", patch(singKit, {{kickLevel, 119}, {snareLevel, 128}, {tomLevel, 129}, {kickTune, 44}, {output, -3}})}, 115, -2, 112},
    GmKit{24, {"Electronic", patch(singKit, {{kickTune, 73}, {drumDecay, 64}, {hatLevel, 135}, {tomTune, 5}})}, 138, 1, 90},
    GmKit{25, {"Analog 808-style", patch(singKit, {{kickTune, 40}, {drumDecay, 125}, {openHatDecay, 112}, {snareLevel, 76}})}, 72, -3, 112},
    GmKit{32, {"Jazz", patch(singKit, {{kickTune, 61}, {kickLevel, 63}, {cymbalLevel, 124}, {tomTune, 3}})}, 87, 1, 116},
    GmKit{40, {"Brush", patch(singKit, {{kickLevel, 52}, {snareLevel, 69}, {hatLevel, 62}, {cymbalDecay, 104}})}, 66, 0, 130},
    GmKit{48, {"Orchestra", patch(singKit, {{kickTune, 35}, {tomTune, -6}, {cymbalDecay, 166}, {percussionLevel, 128}})}, 88, -3, 144},
};

constexpr size_t gmKitIndex(int number) {
    for (size_t i = 0; i < gmKits.size(); ++i)
        if (gmKits[i].programNumber == number) return i;
    return 0;
}
inline constexpr size_t drumChannel = 9;
}
