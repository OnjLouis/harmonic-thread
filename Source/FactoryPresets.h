#pragma once

#include "Tone.h"
#include <initializer_list>
#include <utility>

namespace harmonicthread {
struct Program {
    const char* name;
    Settings values;
};

using Edit = std::pair<Control, float>;

constexpr Settings patch(Settings result, std::initializer_list<Edit> edits) {
    for (const auto& edit : edits) result[edit.first] = edit.second;
    return result;
}

constexpr Settings voiced(Settings settings, VoicingKind model, float amount) {
    return patch(settings, {{voicing, static_cast<float>(model)}, {voicingAmount, amount}});
}

inline constexpr Settings singKeys {
    -21.22f, 6.67f, 4.7f, 33.33f, 70, 35, 16, 8, 1.04f, .7f, 5,
    0, 0, 0, 5, 0, wheelDepth, 100, 2, pitched, 100, 100, 100, 51, 100,
    100, 100, 100, 0, 100, 100,
    0, 20000, 0, 0, 0, 0, static_cast<float>(Destination::vibratoDepth), static_cast<float>(Destination::expression), 0,
    0, 0, static_cast<float>(VoicingKind::classic), 100
};
inline constexpr auto singChords = patch(singKeys, {{output, -30.44f}, {decay, 2.7f}});
inline constexpr auto singBass = patch(singKeys, {{output, -16.95f}, {decay, 1.4f}});
inline constexpr auto singKit = patch(singKeys, {{mode, drums}, {output, 0}, {velocity, 100}});

inline constexpr std::array programs {
    Program{"Sing Keys", singKeys},
    Program{"Sing Chords", singChords},
    Program{"Sing Bass", singBass},
    Program{"Dusk Keys", voiced(patch(singKeys, {{output, -21}, {attack, 12}, {decay, 3.2f}, {release, 85},
        {velocity, 75}, {second, 25}, {third, 12}, {fifth, 3}, {phaseDepth, .32f}}), VoicingKind::tine, 58)},
    Program{"Bright Glass", voiced(patch(singKeys, {{output, -24}, {attack, 3}, {decay, 3.6f}, {release, 115},
        {velocity, 75}, {second, 47}, {third, 22}, {fifth, 13}, {fifthDetune, 4}, {phaseDepth, 1.25f}, {phaseDecay, 9}}), VoicingKind::chime, 65)},
    Program{"Soft Layers", voiced(patch(singKeys, {{output, -24}, {attack, 55}, {decay, .6f}, {release, 420},
        {velocity, 55}, {second, 28}, {third, 12}, {fifth, 7}, {fifthDetune, -3}, {phaseDepth, .45f}, {phaseDecay, 2.5f}}), VoicingKind::ensemble, 40)},
    Program{"Sing Kit", singKit},
    Program{"Soft Tape Kit", patch(singKit, {{kickTune, 43}, {drumDecay, 76}, {kickLevel, 78}, {snareLevel, 65},
        {hatLevel, 40}, {tomLevel, 76}, {tomTune, -3}, {cymbalLevel, 56}, {percussionLevel, 70}, {cymbalDecay, 76}})},
    Program{"Wide Room Kit", patch(singKit, {{kickTune, 55}, {drumDecay, 167}, {spread, 80}, {hatLevel, 77}, {output, -3},
        {tomLevel, 105}, {tomTune, -1}, {cymbalLevel, 89}, {cymbalDecay, 133}, {openHatDecay, 123}})},
    Program{"Pocket Kit", patch(singKit, {{kickTune, 69}, {drumDecay, 57}, {snareLevel, 135}, {hatLevel, 82},
        {tomTune, 4}, {tomLevel, 87}, {cymbalLevel, 83}, {percussionLevel, 118}, {openHatDecay, 82}})},
    Program{"Sub Pulse", voiced(patch(singBass, {{subLevel, 85}, {third, 0}, {fifth, 0}, {second, 8}, {phaseDepth, 0}, {output, -20}}), VoicingKind::pulse, 27)},
    Program{"Reed Bass", voiced(patch(singBass, {{second, 8}, {third, 60}, {fifth, 20}, {subLevel, 20}, {attack, 20}, {harmonicDecay, 2}}), VoicingKind::freeReed, 44)},
    Program{"Rubber Bass", voiced(patch(singBass, {{phaseDepth, 2.6f}, {second, 70}, {phaseDecay, 14}, {harmonicDecay, 7}, {release, 90}}), VoicingKind::slap, 52)},
    Program{"Copper Pluck", voiced(patch(singKeys, {{attack, 1.5f}, {second, 63}, {fifth, 38}, {harmonicDecay, 9}, {decay, 7}, {spread, 25}}), VoicingKind::steel, 68)},
    Program{"Octave Mallets", voiced(patch(singKeys, {{attack, .1f}, {second, 94}, {third, 6}, {fifth, 0}, {phaseDepth, .13f},
        {decay, 6}, {harmonicDecay, 2}, {release, 160}}), VoicingKind::metalBar, 72)},
    Program{"Paper Tines", voiced(patch(singKeys, {{second, 49}, {third, 40}, {fifth, 32}, {fifthDetune, 10},
        {decay, 5.4f}, {harmonicDecay, 4}, {release, 125}}), VoicingKind::tine, 81)},
    Program{"Moonlit Keys", voiced(patch(singKeys, {{attack, 18}, {decay, 1.7f}, {release, 285}, {phaseDepth, .22f}, {spread, 47}}), VoicingKind::detunedPiano, 56)},
    Program{"Toy Bells", voiced(patch(singKeys, {{output, -25}, {attack, .14f}, {decay, 2.3f}, {release, 395}, {second, 6}, {third, 42},
        {fifth, 68}, {fifthDetune, 27}, {phaseDepth, 0}, {harmonicDecay, 1.4f}, {spread, 35}}), VoicingKind::bell, 78)},
    Program{"Ice Chimes", voiced(patch(singKeys, {{output, -28}, {attack, .16f}, {decay, 1.6f}, {release, 540}, {fifth, 96},
        {fifthDetune, -29}, {second, 20}, {third, 23}, {phaseDepth, .18f}, {spread, 87}}), VoicingKind::chime, 88)},
    Program{"Trembling Glass", voiced(patch(singKeys, {{vibratoRate, 5.2f}, {vibratoDepth, 17}, {wheelTarget, wheelRate}, {wheelAmount, 72},
        {fifth, 40}, {fifthDetune, -15}, {attack, 21}, {decay, 1.2f}, {release, 240}}), VoicingKind::metalBar, 50)},
    Program{"Amber Pad", voiced(patch(singKeys, {{output, -25}, {attack, 410}, {decay, .2f}, {release, 970},
        {second, 17}, {third, 8}, {fifth, 8}, {phaseDepth, .19f}, {vibratoDepth, 7}, {spread, 68}}), VoicingKind::roundVowel, 43)},
    Program{"Frozen Choir", voiced(patch(singKeys, {{output, -29}, {attack, 290}, {decay, .1f}, {release, 870}, {second, 43}, {third, 38},
        {fifth, 23}, {fifthDetune, -11}, {phaseDepth, 1.25f}, {phaseDecay, .3f}, {harmonicDecay, .2f}, {spread, 57}}), VoicingKind::openVowel, 71)},
    Program{"Soft Organ", voiced(patch(singKeys, {{output, -26}, {attack, 34}, {decay, 0}, {release, 75}, {second, 32},
        {third, 30}, {fifth, 21}, {subLevel, 37}, {phaseDepth, 0}}), VoicingKind::drawbars, 72)},
    Program{"Chapel Reed", voiced(patch(singKeys, {{output, -26}, {attack, 113}, {decay, 0}, {release, 270}, {second, 11}, {third, 49},
        {fifth, 8}, {subLevel, 13}, {phaseDepth, .17f}, {vibratoRate, 2.1f}, {vibratoDepth, 9}, {spread, 40}}), VoicingKind::pipes, 71)},
    Program{"Pocket Flute", voiced(patch(singKeys, {{attack, 73}, {decay, .4f}, {release, 118}, {second, 7}, {third, 3}, {fifth, 0},
        {phaseDepth, .12f}, {vibratoRate, 5.7f}, {wheelAmount, 46}}), VoicingKind::flute, 82)},
    Program{"Ribbon Lead", voiced(patch(singKeys, {{attack, 14}, {decay, .3f}, {release, 109}, {second, 35}, {third, 29}, {fifth, 10},
        {phaseDepth, 1.38f}, {phaseDecay, .7f}, {bendRange, 12}, {wheelAmount, 62}, {vibratoDepth, 5}}), VoicingKind::fifthStack, 52)},
    Program{"Acid Wire", voiced(patch(singKeys, {{output, -24}, {attack, 2}, {decay, 2.3f}, {release, 60}, {second, 100}, {third, 52},
        {fifth, 42}, {phaseDepth, 3}, {phaseDecay, 8}, {harmonicDecay, 3.3f}, {bendRange, 12}}), VoicingKind::saw, 63)},
    Program{"Game Blip", voiced(patch(singKeys, {{attack, .2f}, {decay, 14}, {release, 18}, {second, 0}, {third, 35},
        {fifth, 17}, {phaseDepth, 0}, {bendRange, 7}}), VoicingKind::pulse, 76)},
    Program{"Pixel Brass", voiced(patch(singChords, {{output, -24}, {attack, 23}, {decay, 1.2f}, {release, 145}, {second, 83},
        {third, 29}, {fifth, 30}, {phaseDepth, 1.8f}, {phaseDecay, 6}, {harmonicDecay, 2.3f}, {wheelAmount, 45}}), VoicingKind::mutedBrass, 55)},
    Program{"Afterimage", voiced(patch(singKeys, {{output, -25}, {attack, 635}, {decay, .5f}, {release, 1400}, {subLevel, 18},
        {fifth, 48}, {fifthDetune, -23}, {harmonicDecay, .7f}, {vibratoRate, .65f}, {vibratoDepth, 26}, {spread, 94}}), VoicingKind::ensemble, 61)},
    Program{"Slow Signal", voiced(patch(singKeys, {{output, -24}, {attack, 68}, {decay, .2f}, {release, 620}, {second, 58}, {third, 20},
        {phaseDepth, 1.3f}, {phaseDecay, 0}, {vibratoRate, .75f}, {vibratoDepth, 25}, {wheelTarget, wheelRate}, {wheelAmount, 100}}), VoicingKind::bell, 52)},
    Program{"Hollow Pluck", voiced(patch(singKeys, {{attack, 2.3f}, {decay, 8.5f}, {release, 90}, {second, 2}, {third, 82},
        {fifth, 23}, {phaseDepth, 0}, {harmonicDecay, 2.9f}}), VoicingKind::woodenBar, 51)},
};

constexpr Program colour(const char* name, VoicingKind voice, float amount, std::initializer_list<Edit> edits) {
    return {name, voiced(patch(singKeys, edits), voice, amount)};
}

inline constexpr std::array extraPrograms {
    // Bass and electronic rhythm
    colour("Kitchen Sink Funk", VoicingKind::slap, 92, {{output,-23},{attack,.2f},{decay,3.8f},{subLevel,66},{phaseDepth,2.5f},{phaseDecay,18},{cutoff,1900},{resonance,48}}),
    colour("Neon Crawler", VoicingKind::saw, 96, {{output,-23},{decay,0.4f},{subLevel,84},{cutoff,460},{resonance,61},{keyTrack,75},{modDestination,7},{wheelAmount,34}}),
    colour("Square Deal", VoicingKind::pulse, 86, {{output,-22},{attack,1.3f},{release,47},{second,0},{third,68},{fifth,52},{phaseDepth,0},{subLevel,31}}),
    colour("Velcro Bass", VoicingKind::drive, 94, {{output,-23},{attack,.35f},{decay,5.2f},{second,67},{third,54},{phaseDepth,1.6f},{cutoff,2600},{velocityColour,67}}),
    colour("Octopus Walk", VoicingKind::mechanical, 49, {{output,-23},{attack,5},{decay,1.7f},{release,95},{subLevel,88},{vibratoRate,7.8f},{vibratoDepth,57},{cutoff,2430}}),
    colour("Boot Rubber", VoicingKind::bass, 97, {{output,-19},{attack,.45f},{decay,2.1f},{release,42},{second,46},{phaseDepth,2.85f},{phaseDecay,22},{subLevel,52}}),
    colour("Sewer Bubbler", VoicingKind::roundVowel, 92, {{output,-23},{attack,9},{decay,1.8f},{subLevel,38},{cutoff,780},{resonance,87},{phaseDepth,2.76f},{phaseDecay,2.2f}}),
    colour("Cartridge Bass", VoicingKind::pulse, 98, {{output,-23},{attack,.12f},{decay,8},{release,27},{subLevel,60},{second,3},{third,100},{fifth,0},{cutoff,4200}}),
    colour("Synapse Clav", VoicingKind::pickup, 90, {{output,-22},{attack,.11f},{decay,7.2f},{release,30},{second,79},{third,43},{harmonicDecay,14},{cutoff,7200}}),
    colour("Magnet Train", VoicingKind::fifthStack, 82, {{output,-26},{attack,39},{decay,0.1f},{release,315},{subLevel,89},{cutoff,980},{resonance,62},{vibratoRate,1.05f},{vibratoDepth,39}}),
    colour("Low Voltage", VoicingKind::classic, 100, {{output,-19},{attack,7},{decay,0.9f},{release,79},{second,2},{third,4},{fifth,0},{phaseDepth,0},{subLevel,100},{cutoff,720}}),
    colour("Sidewalk Wah", VoicingKind::buzzyReed, 88, {{output,-24},{attack,2.4f},{decay,2.8f},{release,63},{subLevel,41},{cutoff,1120},{resonance,93},{keyTrack,67},{pressureDestination,7}}),
    // Keys and plucked oddities
    colour("Tinfoil Rhodes", VoicingKind::tine, 90, {{output,-23},{attack,1.1f},{decay,2.6f},{release,250},{fifth,63},{fifthDetune,28},{harmonicDecay,10},{chorusSend,36}}),
    colour("Runaway Clavinet", VoicingKind::pickup, 88, {{output,-22},{attack,.1f},{decay,11},{release,45},{phaseDepth,2.9f},{phaseDecay,23},{cutoff,3150},{resonance,56}}),
    colour("Unplugged Arcade", VoicingKind::quill, 92, {{output,-24},{attack,.5f},{decay,5.4f},{release,69},{second,7},{third,73},{vibratoDepth,11},{vibratoRate,13.2f}}),
    colour("Plastic Mandolin", VoicingKind::nylon, 87, {{output,-27},{attack,.16f},{decay,4.5f},{release,110},{second,66},{fifth,49},{fifthDetune,-24},{spread,71},{chorusSend,29}}),
    colour("Forked Springs", VoicingKind::steel, 91, {{output,-26},{attack,.15f},{decay,3.1f},{release,226},{phaseDepth,2.4f},{phaseDecay,12},{fifth,79},{fifthDetune,30},{reverbSend,26}}),
    colour("Cardboard Piano", VoicingKind::piano, 80, {{output,-18},{attack,.81f},{decay,4.1f},{release,148},{cutoff,1620},{resonance,39},{airLevel,9},{velocityColour,65}}),
    colour("Tines Through Water", VoicingKind::tine, 100, {{output,-24},{attack,29},{decay,0.9f},{release,378},{second,8},{fifth,35},{vibratoRate,3.2f},{vibratoDepth,41},{cutoff,3700},{chorusSend,74}}),
    colour("Bug Zapper Harp", VoicingKind::drive, 84, {{output,-27},{attack,.23f},{decay,9.6f},{release,106},{phaseDepth,2.85f},{fifth,100},{harmonicDecay,16},{airLevel,18}}),
    colour("Space Bar", VoicingKind::reedKeys, 68, {{output,-22},{attack,.7f},{decay,2.3f},{release,215},{subLevel,26},{second,53},{fifth,34},{cutoff,3050},{reverbSend,45}}),
    colour("Hand Crank Organ", VoicingKind::organPercussion, 95, {{output,-26},{attack,6},{decay,0},{release,106},{phaseDepth,1.5f},{vibratoRate,5.1f},{vibratoDepth,31},{chorusSend,31}}),
    colour("Dollhouse Wurl", VoicingKind::reedKeys, 99, {{output,-24},{attack,11},{decay,1.1f},{release,207},{second,48},{third,70},{fifthDetune,-26},{vibratoRate,8.65f},{vibratoDepth,17}}),
    colour("Bent Penny Keys", VoicingKind::detunedPiano, 94, {{output,-25},{attack,2.1f},{decay,3},{release,375},{fifth,73},{fifthDetune,24},{vibratoRate,1.9f},{vibratoDepth,37},{spread,90}}),
    // Struck instruments and resonators
    colour("Saucepan Choir", VoicingKind::metalBar, 98, {{output,-28},{attack,.1f},{decay,1.9f},{release,508},{second,2},{fifth,95},{fifthDetune,27},{reverbSend,42}}),
    colour("Pinball Tokens", VoicingKind::chime, 98, {{output,-27},{attack,.1f},{decay,6.6f},{release,178},{second,66},{third,51},{phaseDepth,1.2f},{harmonicDecay,4.4f}}),
    colour("Knuckle Knock", VoicingKind::woodenBar, 100, {{output,-19},{attack,.1f},{decay,14},{release,33},{second,28},{fifth,0},{subLevel,36},{cutoff,1650}}),
    colour("Rooftop Gamelan", VoicingKind::bell, 96, {{output,-25},{attack,.1f},{decay,3.4f},{release,319},{second,2},{third,32},{fifth,49},{phaseDepth,.55f},{spread,92}}),
    colour("Tin Roof Droplets", VoicingKind::bottle, 86, {{output,-22},{attack,.26f},{decay,12.6f},{release,227},{second,13},{third,0},{fifth,2},{phaseDepth,0},{reverbSend,55}}),
    colour("Gong Wrong", VoicingKind::metalNoise, 76, {{output,-30},{attack,5.5f},{decay,1.3f},{release,1120},{second,11},{third,35},{fifth,29},{cutoff,2600},{resonance,58}}),
    colour("Metric Marimba", VoicingKind::woodenBar, 78, {{output,-20},{attack,.1f},{decay,7.4f},{release,119},{second,45},{third,19},{subLevel,29},{keyTrack,100},{cutoff,3700}}),
    colour("Glass Raindrop", VoicingKind::chime, 68, {{output,-24},{attack,.1f},{decay,9.8f},{release,488},{second,25},{fifth,12},{phaseDepth,2.79f},{phaseDecay,25},{reverbSend,65}}),
    colour("Metal Moth", VoicingKind::metalBar, 89, {{output,-25},{attack,.1f},{decay,0.8f},{release,820},{third,21},{fifth,11},{vibratoRate,6.45f},{vibratoDepth,49},{chorusSend,42}}),
    colour("Stomp Skin", VoicingKind::skin, 100, {{output,-21},{attack,.1f},{decay,8.2f},{release,91},{second,5},{third,8},{fifth,0},{subLevel,76},{cutoff,2730}}),
    colour("Broken Bell Tree", VoicingKind::bell, 94, {{output,-26},{attack,.1f},{decay,2.5f},{release,904},{second,57},{third,7},{fifth,75},{fifthDetune,-29},{harmonicDecay,2.6f},{reverbSend,31}}),
    colour("Kettle Splashes", VoicingKind::metalNoise, 81, {{output,-22},{attack,.1f},{decay,15.2f},{release,249},{second,6},{third,0},{fifth,3},{airLevel,20},{cutoff,7300}}),
    // Leads with expressive pitch, pressure or modulation
    colour("Melted Joystick", VoicingKind::pulse, 100, {{output,-25},{attack,13},{decay,0.1f},{release,178},{third,74},{phaseDepth,1.4f},{bendRange,24},{vibratoRate,6.15f},{pressureDestination,1}}),
    colour("Fifth Street Siren", VoicingKind::fifthStack, 100, {{output,-28},{attack,37},{decay,0.1f},{release,443},{second,41},{third,25},{vibratoDepth,71},{vibratoRate,2.4f},{bendRange,12}}),
    colour("Vowel Gremlin", VoicingKind::openVowel, 98, {{output,-24},{attack,4},{decay,0.4f},{release,137},{phaseDepth,2.35f},{phaseDecay,0.8f},{cutoff,1550},{resonance,74},{pressureDestination,7}}),
    colour("Skid Reed", VoicingKind::saxophone, 92, {{output,-23},{attack,13},{decay,0.2f},{release,82},{second,71},{fifth,56},{airLevel,24},{vibratoRate,7.35f},{bendRange,12}}),
    colour("Octave Laser", VoicingKind::saw, 98, {{output,-24},{attack,.2f},{decay,2.7f},{release,58},{subLevel,55},{second,73},{phaseDepth,3},{phaseDecay,8.9f},{bendRange,24}}),
    colour("Parcel of Bees", VoicingKind::buzzyReed, 100, {{output,-29},{attack,18},{decay,0.1f},{release,275},{third,68},{fifth,42},{fifthDetune,30},{vibratoRate,12.7f},{vibratoDepth,38}}),
    colour("Whistling Telex", VoicingKind::whistle, 96, {{output,-23},{attack,54},{decay,0.2f},{release,180},{second,0},{third,2},{fifth,0},{phaseDepth,0},{vibratoDepth,22},{modDestination,2}}),
    colour("Brass on Skates", VoicingKind::mutedBrass, 80, {{output,-25},{attack,66},{decay,0.3f},{release,155},{second,69},{phaseDepth,1.82f},{cutoff,4430},{vibratoDepth,33},{pressureDestination,3}}),
    colour("Harmonic Goblin", VoicingKind::clarinet, 94, {{output,-23},{attack,14},{decay,0.4f},{release,118},{second,3},{third,100},{fifth,70},{keyTrack,80},{bendRange,7},{modDestination,6}}),
    colour("Duct Tape Trumpet", VoicingKind::horn, 97, {{output,-25},{attack,20},{decay,0.8f},{release,180},{second,86},{third,49},{phaseDepth,1.95f},{velocityColour,87},{pressureDestination,4}}),
    colour("Signal Skater", VoicingKind::freeReed, 87, {{output,-24},{attack,15},{decay,0.3f},{release,112},{fifth,42},{phaseDepth,2.2f},{phaseDecay,3.7f},{vibratoRate,9.7f},{bendRange,19}}),
    colour("Cartoon Mercury", VoicingKind::mechanical, 75, {{output,-23},{attack,3},{decay,1.3f},{release,120},{second,68},{cutoff,3410},{resonance,52},{vibratoRate,3.3f},{vibratoDepth,63},{modDestination,2}}),
    // Sustained and moving textures
    colour("Vapor Locksmith", VoicingKind::ensemble, 100, {{output,-28},{attack,615},{decay,0.1f},{release,1470},{second,53},{fifth,47},{fifthDetune,28},{vibratoRate,0.8f},{vibratoDepth,28},{chorusSend,58}}),
    colour("Elevator to Neptune", VoicingKind::pipes, 100, {{output,-29},{attack,721},{decay,0},{release,1710},{second,44},{subLevel,39},{airLevel,34},{keyTrack,-47},{cutoff,1270},{reverbSend,66}}),
    colour("Antenna Forest", VoicingKind::tremoloBow, 84, {{output,-28},{attack,325},{decay,0.2f},{release,1010},{second,38},{fifth,63},{phaseDepth,1.8f},{vibratoRate,0.75f},{vibratoDepth,24},{spread,94}}),
    colour("VHS Snowfall", VoicingKind::noise, 72, {{output,-23},{attack,459},{decay,0.3f},{release,1700},{second,15},{third,3},{fifth,1},{cutoff,2050},{keyTrack,68},{resonance,80},{chorusSend,43}}),
    colour("Choir of Broken Radios", VoicingKind::openVowel, 91, {{output,-29},{attack,208},{decay,0.2f},{release,904},{second,44},{third,77},{phaseDepth,1.7f},{phaseDecay,0.5f},{airLevel,25},{cutoff,1560}}),
    colour("Submerged Streetlights", VoicingKind::roundVowel, 93, {{output,-25},{attack,562},{decay,0.2f},{release,1340},{second,13},{fifth,1},{cutoff,680},{resonance,76},{vibratoRate,1.55f},{vibratoDepth,57},{chorusSend,67}}),
    colour("Bubble Wrap Clouds", VoicingKind::bell, 92, {{output,-28},{attack,183},{decay,0.3f},{release,1495},{second,8},{fifthDetune,21},{phaseDepth,2.65f},{phaseDecay,0.2f},{reverbSend,58}}),
    colour("Doppler Window", VoicingKind::bow, 95, {{output,-27},{attack,245},{decay,0.1f},{release,1150},{second,41},{fifth,22},{vibratoRate,2.2f},{vibratoDepth,87},{bendRange,12},{chorusSend,39}}),
    colour("Carpet of Teeth", VoicingKind::mechanical, 55, {{output,-27},{attack,361},{decay,0.1f},{release,898},{third,25},{fifth,31},{phaseDepth,2.6f},{phaseDecay,0},{cutoff,4710},{spread,82}}),
    colour("Amber Static", VoicingKind::breath, 73, {{output,-22},{attack,496},{decay,0.2f},{release,1140},{second,19},{third,6},{fifth,4},{airLevel,38},{cutoff,1750},{resonance,69}}),
    colour("Artificial Twilight", VoicingKind::airJet, 88, {{output,-25},{attack,728},{decay,0.1f},{release,1690},{second,7},{fifth,0},{phaseDepth,.1f},{vibratoRate,0.45f},{vibratoDepth,46},{reverbSend,70}}),
    colour("Lopsided Halo", VoicingKind::fifthStack, 70, {{output,-31},{attack,710},{decay,0.1f},{release,1880},{subLevel,32},{fifth,54},{fifthDetune,-30},{chorusSend,80},{reverbSend,52}}),
    // Synthetic sound effects, short events and playable noise
    colour("Leaky Spacesuit", VoicingKind::noise, 97, {{output,-16},{attack,55},{decay,1.6f},{release,543},{second,0},{third,0},{fifth,0},{cutoff,1640},{resonance,87},{keyTrack,65},{pressureDestination,7}}),
    colour("Dial Tone from Mars", VoicingKind::mechanical, 99, {{output,-23},{attack,5},{decay,0.8f},{release,161},{second,29},{third,63},{phaseDepth,2.3f},{vibratoRate,18},{vibratoDepth,69}}),
    colour("Turbo Printer", VoicingKind::metalNoise, 92, {{output,-21},{attack,.35f},{decay,5.5f},{release,72},{second,25},{third,47},{fifth,27},{airLevel,49},{cutoff,3700},{resonance,67}}),
    colour("Pigeon in the Engine", VoicingKind::bottle, 93, {{output,-22},{attack,53},{decay,2.8f},{release,177},{second,1},{third,7},{fifth,0},{vibratoRate,10.6f},{vibratoDepth,94},{cutoff,1610}}),
    colour("Spectral Whoosh", VoicingKind::noise, 100, {{output,-19},{attack,617},{decay,0.5f},{release,1310},{second,1},{third,1},{fifth,0},{cutoff,4800},{keyTrack,93},{reverbSend,72}}),
    colour("Arcade Save Point", VoicingKind::chime, 91, {{output,-24},{attack,11},{decay,4.6f},{release,801},{second,53},{third,21},{fifth,8},{vibratoRate,1.55f},{vibratoDepth,53},{chorusSend,67}}),
    colour("Reverse Blink", VoicingKind::pulse, 95, {{output,-24},{attack,237},{decay,1.3f},{release,16},{second,0},{third,45},{fifth,12},{vibratoRate,4.35f},{vibratoDepth,29}}),
    colour("Alien Cutlery", VoicingKind::metalNoise, 99, {{output,-24},{attack,.1f},{decay,6.2f},{release,372},{second,7},{third,8},{fifth,4},{cutoff,11500},{reverbSend,45}}),
    colour("Cosmic Velcro", VoicingKind::breath, 96, {{output,-19},{attack,.1f},{decay,4.5f},{release,88},{second,2},{third,3},{fifth,0},{airLevel,33},{cutoff,1460},{resonance,94},{modDestination,7}}),
    colour("Mosquito Calibration", VoicingKind::whistle, 92, {{output,-27},{attack,96},{decay,0.3f},{release,39},{second,13},{third,0},{fifth,9},{vibratoRate,17.9f},{vibratoDepth,91},{bendRange,24}}),
    colour("Toy Reactor", VoicingKind::mechanical, 97, {{output,-27},{attack,269},{decay,0.1f},{release,599},{subLevel,79},{phaseDepth,3},{phaseDecay,0},{vibratoRate,0.55f},{vibratoDepth,71},{cutoff,1350}}),
    colour("Broadcast Lost", VoicingKind::noise, 93, {{output,-24},{attack,12},{decay,0.2f},{release,270},{second,55},{third,27},{fifth,10},{phaseDepth,2.65f},{phaseDecay,0},{cutoff,3200},{resonance,79}}),
    // Odd acoustic hybrids
    colour("Rubber Oboe", VoicingKind::doubleReed, 93, {{output,-25},{attack,34},{decay,0.6f},{release,113},{second,81},{third,17},{phaseDepth,2.2f},{phaseDecay,6.2f},{vibratoDepth,28}}),
    colour("Whale Tuba", VoicingKind::brass, 98, {{output,-28},{attack,265},{decay,0.1f},{release,491},{subLevel,91},{cutoff,1220},{resonance,66},{vibratoRate,1.15f},{vibratoDepth,44}}),
    colour("Air Guitar Literally", VoicingKind::breath, 74, {{output,-20},{attack,.24f},{decay,4.2f},{release,142},{second,64},{third,34},{fifth,22},{phaseDepth,1.76f},{airLevel,18},{cutoff,5700}}),
    colour("Cello in the Vent", VoicingKind::bow, 100, {{output,-27},{attack,110},{decay,0.2f},{release,354},{second,42},{third,61},{subLevel,28},{cutoff,1930},{resonance,83},{airLevel,23}}),
    colour("Banjo Satellite", VoicingKind::quill, 100, {{output,-27},{attack,.1f},{decay,8.7f},{release,198},{second,68},{third,45},{fifth,57},{fifthDetune,28},{harmonicDecay,7},{reverbSend,49}}),
    colour("Flute with Fangs", VoicingKind::flute, 92, {{output,-24},{attack,24},{decay,0.4f},{release,210},{second,74},{third,11},{fifth,38},{phaseDepth,2.72f},{phaseDecay,5.6f},{airLevel,25}}),
    colour("Accordion Hiccup", VoicingKind::freeReed, 100, {{output,-28},{attack,21},{decay,1.3f},{release,120},{second,60},{third,15},{fifth,51},{vibratoRate,3.65f},{vibratoDepth,65},{spread,52}}),
    colour("Pipes of the Dishwasher", VoicingKind::pipes, 84, {{output,-29},{attack,58},{decay,0.1f},{release,282},{second,54},{third,33},{fifth,30},{airLevel,41},{vibratoRate,3.1f},{vibratoDepth,38}}),
    colour("Muted Mains Hum", VoicingKind::drawbars, 92, {{output,-30},{attack,72},{decay,0},{release,411},{subLevel,46},{second,64},{third,24},{fifth,18},{cutoff,780},{resonance,55}}),
    colour("Bowed Glass Reeds", VoicingKind::tremoloBow, 72, {{output,-27},{attack,93},{decay,0.5f},{release,492},{second,49},{fifth,85},{fifthDetune,27},{phaseDepth,1.68f},{chorusSend,42}}),
    colour("Tacky Timpani", VoicingKind::skin, 92, {{output,-23},{attack,.16f},{decay,4.6f},{release,283},{second,39},{third,27},{subLevel,70},{phaseDepth,2.49f},{phaseDecay,21}}),
    colour("Fizzy Harmonica", VoicingKind::buzzyReed, 89, {{output,-25},{attack,61},{decay,0.4f},{release,182},{second,54},{third,41},{phaseDepth,1.88f},{airLevel,36},{cutoff,3890},{velocityColour,83}}),
    // Self-contained kits, then a last row of performance sounds
    Program{"Pocket Calculator Kit", patch(singKit, {{kickTune,83},{drumDecay,37},{tomTune,10},{tomLevel,113},{snareLevel,137},{hatLevel,95},{percussionLevel,143},{cymbalDecay,43}})},
    Program{"Deep Locker Kit", patch(singKit, {{kickTune,32},{kickLevel,150},{drumDecay,156},{snareLevel,111},{hatLevel,38},{tomTune,-10},{tomLevel,137},{cymbalLevel,39},{reverbSend,43}})},
    Program{"Silverware Kit", patch(singKit, {{kickTune,68},{kickLevel,76},{snareLevel,91},{hatLevel,117},{tomTune,7},{cymbalLevel,142},{cymbalDecay,173},{openHatDecay,144},{spread,100}})},
    Program{"Dry Rubber Kit", patch(singKit, {{kickTune,54},{kickLevel,123},{drumDecay,48},{snareLevel,149},{hatLevel,57},{tomTune,-4},{cymbalDecay,33},{openHatDecay,46},{percussionLevel,125}})},
    Program{"Bleach Splash Kit", patch(singKit, {{kickTune,75},{drumDecay,124},{tomLevel,62},{snareLevel,73},{hatLevel,110},{cymbalLevel,141},{chorusSend,78},{reverbSend,39},{spread,89}})},
    Program{"Subway Platform Kit", patch(singKit, {{kickTune,39},{kickLevel,131},{drumDecay,134},{snareLevel,145},{tomTune,-8},{percussionLevel,103},{openHatDecay,156},{spread,95},{reverbSend,69}})},
    colour("Squelch for Supper", VoicingKind::saw, 97, {{output,-24},{attack,1.4f},{decay,2.2f},{release,129},{subLevel,57},{phaseDepth,3},{phaseDecay,10},{cutoff,1260},{resonance,92},{modDestination,7}}),
    colour("Sub Octave Keytar", VoicingKind::pulse, 78, {{output,-24},{attack,8},{decay,0.6f},{release,170},{subLevel,75},{second,16},{third,68},{phaseDepth,1.49f},{bendRange,12},{pressureDestination,3}}),
    colour("Weather Balloon Bass", VoicingKind::roundVowel, 81, {{output,-24},{attack,70},{decay,0.3f},{release,362},{subLevel,98},{second,23},{third,28},{cutoff,719},{resonance,69},{pressureDestination,7}}),
    colour("Interference Pattern", VoicingKind::ensemble, 93, {{output,-28},{attack,327},{decay,0.2f},{release,1170},{second,62},{fifth,74},{fifthDetune,30},{phaseDepth,2.5f},{phaseDecay,0.3f},{modDestination,6},{pressureDestination,1}}),
    colour("Midnight Loading Screen", VoicingKind::detunedPiano, 91, {{output,-26},{attack,7.5f},{decay,1.4f},{release,960},{second,30},{fifth,19},{vibratoRate,1.4f},{vibratoDepth,23},{chorusSend,30},{reverbSend,60}}),
    colour("Threadbare Transmission", VoicingKind::fifthStack, 88, {{output,-29},{attack,368},{decay,0.2f},{release,1600},{second,44},{third,0},{fifth,53},{fifthDetune,-24},{phaseDepth,2.4f},{modDestination,4},{reverbSend,61}}),
};

inline constexpr int midiProgramCount = 128;
inline constexpr int factoryBankMsb = 64;
inline constexpr int factoryBank = factoryBankMsb * midiProgramCount;
static_assert(programs.size() + extraPrograms.size() == midiProgramCount);

constexpr const Program& factoryProgram(size_t program) {
    if (program < programs.size()) return programs[program];
    return extraPrograms[program - programs.size()];
}
}
