// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.21 B (Phase 119, user 2026-12-30): for every built-in instrument but the Synth family, where it comes
// from, a line of history and how it is normally played — shown under the range line on the Notes tab and listed in
// docs/Instruments.md. Variants ("Koto (additive)", "Gamelan (pelog)", "E-piano (FM 6)") use their base instrument's
// text. Short and general on purpose. Pure C++ (no JUCE).
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include <string_view>

namespace lmw::instruments
{

struct Info
{
    std::string_view name, origin, history, played;
};

inline constexpr Info infos[]{
    // Woodwinds
    {"Flute", "Europe; flutes of bone are among the oldest instruments known (about 40 000 years).",
     "The modern metal flute with its key system is Theobald Boehm's design of the 1840s.",
     "Held sideways; the player blows across the mouth hole, the keys choose the note, overblowing gives higher "
     "octaves."},
    {"Recorder", "Europe, from the Middle Ages.",
     "Much loved in the Renaissance and Baroque, then forgotten; revived in the 20th century, now often the first "
     "school instrument.",
     "Held straight down; blown through a duct, so the tone speaks easily; finger holes, the thumb hole half open for "
     "high notes."},
    {"Choral flute", "A synth idea: several flutes played together, as a small flute choir.",
     "Flute choirs (several sizes of flute) became common in the 20th century.",
     "Chords with both hands; the voices spread over left and right."},
    {"Oboe", "France, around 1650, from the louder shawm.",
     "Built by the Hotteterre family for the court of Louis XIV; the orchestra tunes to its A.",
     "A double reed held between the lips; strong breath support, a clear nasal tone; legato lines."},
    {"Cor anglais", "Europe, early 18th century; neither English nor a horn.",
     "An alto oboe a fifth lower, with a pear-shaped bell; famous solos in Dvorak's New World symphony.",
     "Double reed on a bent metal crook; slow, singing solo lines."},
    {"Clarinet", "Germany (Nuremberg), around 1700, by Johann Christoph Denner, from the chalumeau.",
     "Mozart wrote some of its best-known music; central in orchestra, wind band, klezmer and early jazz.",
     "A single reed on a mouthpiece; it overblows a twelfth, so it has a dark low and a bright high register."},
    {"Bassoon", "Europe, 17th century, from the dulcian.", "The bass of the woodwinds; its long tube is folded in two.",
     "Double reed on a bent crook, held diagonally; bass lines, and comic or melancholy solos."},
    // Spec S5.56 (Phase 122): new with the FM 6 woodwinds
    {"Piccolo", "Europe, 18th century: a flute half the size, an octave higher.",
     "In the orchestra from the early 19th century (Beethoven); the bright top of marches and wind bands.",
     "Held and blown as the flute; the highest notes pierce through the whole orchestra, so it is used sparingly."},
    {"Bass clarinet", "Europe, late 18th century; the modern form from Adolphe Sax in the 1830s.",
     "An octave below the clarinet; used by Wagner and in modern jazz (Eric Dolphy).",
     "A single reed; a curved neck and an upturned bell, played sitting or on a peg; a warm, dark low register."},
    {"Alto sax", "Belgium / France, 1840s, invented by Adolphe Sax.",
     "First for military bands; in jazz from the 1920s, the voice of Charlie Parker; also in pop and classical music.",
     "A single reed on a metal body with a conical bore; strong, singing lines, bends and growls."},
    {"Tenor sax", "Belgium / France, 1840s, invented by Adolphe Sax.",
     "A fourth below the alto; the classic jazz tenor of Coleman Hawkins, Lester Young and John Coltrane; rock and R&B.",
     "Held across the body on a neck strap; a full, husky tone, from soft breathy ballads to loud solos."},
    {"Ocarina",
     "Clay vessel flutes are ancient (China, the Americas); the modern ocarina is from Budrio, Italy, "
     "1853.",
     "Giuseppe Donati made it in sizes like an orchestra; known from folk music and video games.",
     "A closed vessel with a duct; covering holes raises the pitch; a small range, no overblowing; soft and round."},
    {"Pan flute", "Many cultures: the Andes (siku), Romania (nai), Melanesia, ancient Greece (syrinx).",
     "Named after the Greek god Pan; Romanian nai players made it known in the 1970s.",
     "A row of closed pipes; the player blows across them, moving the instrument; one pipe per note, breathy "
     "attacks."},
    {"Bansuri", "India; a bamboo flute linked to Krishna.",
     "Pannalal Ghosh and later Hariprasad Chaurasia brought the long bansuri into Hindustani classical music.",
     "Held sideways; six or seven holes, no keys; slides and bends between notes with half-covered holes; a drone "
     "behind it."},
    {"Duduk", "Armenia; apricot wood.",
     "Played for well over a thousand years; on UNESCO's list of intangible heritage; known from film scores.",
     "A very large double reed; a soft, mournful tone; slow melodies, often over a second duduk holding a drone."},
    {"Ney", "The Middle East: Persia, Turkey, the Arab world; one of the oldest flutes still played.",
     "Central to Sufi music (the Mevlevi), a symbol of longing in Rumi's poetry.",
     "An open reed cane blown at the rim, held at an angle; breathy, with slides and the quarter tones of the "
     "maqam."},
    {"Shakuhachi", "Japan, from a Chinese flute of the Tang era.",
     "Played by komuso monks of the Fuke sect as meditation (suizen) from the 17th century.",
     "End-blown bamboo, five holes; pitch bent by moving the head (meri / kari); breath noise is part of the "
     "music."},
    // Brass
    {"Trumpet", "Ancient (Egypt, Tutankhamun's trumpets); the valve trumpet is from Germany, about 1815.",
     "Natural trumpets played signals and Baroque fanfares; valves gave all notes; leading voice in jazz.",
     "Lips buzz in a cup mouthpiece; three valves and the lips choose the note; bright, loud, also soft with a "
     "mute."},
    {"French horn", "Germany and France, from the hunting horn.",
     "Valves came in the 1810s-30s; the horn blends with woodwinds and brass alike.",
     "Buzzed lips in a funnel mouthpiece, the right hand in the bell shapes the tone; warm, often slow lines."},
    {"Trombone", "Europe, 15th century, from the sackbut.",
     "Long the voice of church music; in the orchestra since Beethoven's fifth symphony; big in jazz and ska.",
     "A slide instead of valves: seven positions, glissandos possible; buzzed lips."},
    {"Brass", "A brass section: trumpets, horns and trombones together.",
     "Brass sections drive big band, soul and film music.", "Chords and short accented stabs; swells."},
    {"Didgeridoo", "Northern Australia; Aboriginal peoples of Arnhem Land.",
     "Rock art suggests at least 1 500 years; a eucalyptus trunk hollowed by termites.",
     "A drone: buzzing lips, voice sounds and circular breathing (in through the nose while blowing on), with "
     "rhythmic accents."},
    // Strings
    {"Violin", "Northern Italy, early 16th century (Cremona: Amati, later Stradivari and Guarneri).",
     "The lead of the orchestra and the string quartet; also folk fiddle around the world.",
     "Bowed or plucked; no frets, so pitch is free; vibrato with the left hand; legato lines and fast passages."},
    {"String section", "The orchestra's violins, violas, cellos and double basses together.",
     "The core of the orchestra since the Baroque.",
     "Long held chords and lines; slow swells; many players make a soft, wide sound."},
    {"Erhu", "China; from the huqin fiddles brought along the Silk Road about a thousand years ago.",
     "Liu Tianhua made it a concert instrument in the 1920s; the voice of Chinese melody.",
     "Two strings, the bow hair runs between them; no fingerboard: the fingers press the strings in the air, sliding "
     "between notes."},
    // Keyboards
    {"Piano", "Italy, about 1700, by Bartolomeo Cristofori.",
     "Its loud-and-soft by touch replaced the harpsichord; the home instrument of the 19th century.",
     "Hammers strike the strings; harder is louder and brighter; the right pedal lets the strings ring on."},
    {"Electric piano", "USA: Rhodes and Wurlitzer, 1950s-60s; the FM electric piano from Japan's Yamaha DX7, 1983.",
     "The sound of soul, jazz-rock and 1980s ballads.",
     "As a piano, but with a bell-like attack; harder notes bark or chime; chords with tremolo or chorus."},
    {"Harpsichord", "Italy and Flanders, 15th century.",
     "The keyboard of the Baroque (Bach, Scarlatti, Couperin); replaced by the piano, revived in the 20th century.",
     "Quills pluck the strings: the same loudness whatever the touch; ornaments and fast lines, a key up stops the "
     "note."},
    {"Clavinet", "Germany: Hohner, 1960s, from the clavichord.", "A funk keyboard (Stevie Wonder's Superstition).",
     "Tangents hit the strings, pickups amplify them; short, rhythmic, percussive riffs."},
    {"Organ", "Ancient Greece (the hydraulis, 3rd century BC).",
     "Pipe organs grew with the churches of Europe; electric organs followed in the 20th century.",
     "The sound holds as long as a key is down; stops (drawbars) mix the pipes; chords and sustained lines."},
    {"Church organ", "Europe; the great pipe organs of churches and cathedrals.",
     "Bach's chorales and fugues; some organs have thousands of pipes.",
     "Several keyboards and a pedalboard; full chords that hold, in a large reverberant space."},
    {"Jazz organ", "USA: the Hammond organ, 1935, with its drawbars and the Leslie rotating speaker.",
     "Jimmy Smith made it a jazz voice; then gospel, soul and rock.",
     "Drawbar sound, a percussive click; right-hand lines over left-hand chords, the Leslie speeding up and down."},
    {"Harmonium", "France (Debain, 1840); a reed organ; carried to India in the 19th century.",
     "Now the bed of Indian music: qawwali, bhajan, Hindustani song.",
     "A hand pumps the bellows, the other plays; chords and drones; no change by touch."},
    {"Celesta", "France: Auguste Mustel, 1886.", "Famous from Tchaikovsky's Dance of the Sugar Plum Fairy (1892).",
     "Hammers strike steel plates over wooden resonators; soft, bell-like; a damper pedal."},
    {"Bells", "A synth idea: bells built from their own partials, as a tuned bell set.",
     "Tuned bells of bronze are thousands of years old in China.", "Single notes or chords left to ring."},
    {"Tubular bells", "Europe, late 19th century; as church bells in the orchestra.",
     "Often used for the sound of church bells in orchestral works; known from Mike Oldfield's Tubular Bells.",
     "Struck at the top with a hammer; long ring, a damper pedal stops it."},
    // Plucked & mallets
    {"Guitar",
     "Spain; from the vihuela and the Baroque guitar; the modern classical form by Antonio de Torres, "
     "1850s.",
     "Spread around the world; the steel-string and electric guitar drive folk, blues and rock.",
     "Plucked with fingers or a pick; frets fix the pitch; chords and melody, slides and bends."},
    {"Music box", "Switzerland, 1796 (Antoine Favre); the comb of steel teeth.",
     "Cylinder boxes first, then the disc music boxes of the 1880s-1900s.",
     "Pins on a turning cylinder or disc pluck the comb; no player: the box plays its tune."},
    {"Kalliope", "Germany: Kalliope Musikwerke, Leipzig, around 1900; a disc music box.",
     "Its punched metal discs could be changed, so one box played many tunes; also with bells.",
     "Wound up, the disc turns and plucks the comb; long ringing notes."},
    {"Marimba", "Central America (Guatemala, Mexico), from African xylophones such as the balafon.",
     "The national instrument of Guatemala; a concert instrument since the 20th century.",
     "Wooden bars over tubes, struck with soft mallets, often two per hand; rolls for long notes."},
    {"Vibraphone", "USA, 1920s.", "A jazz voice through Lionel Hampton and Milt Jackson.",
     "Metal bars over tubes with turning discs (the vibrato); soft mallets; a pedal damps or lets them ring."},
    {"Balafon", "West Africa (Mali, Guinea, Burkina Faso); the Mande people.",
     "Known since at least the 14th century; played by griots (jeli) who keep history in song.",
     "Wooden bars over gourd resonators with buzzing membranes; struck with mallets; fast repeated figures."},
    {"Gamelan", "Indonesia: Java and Bali.",
     "Court and temple orchestras of bronze for centuries; inspired Debussy at the 1889 Paris exhibition.",
     "Bronze metallophones and gongs struck with mallets; parts that interlock; slendro or pelog tuning; notes "
     "damped by hand."},
    {"Kalimba",
     "Africa: the mbira of the Shona (Zimbabwe), about a thousand years old; the name kalimba for Hugh "
     "Tracey's version, 1950s.",
     "The mbira is played at ceremonies to call the ancestors.",
     "Metal tongues on a board or box, plucked with the thumbs; repeated interlocking patterns."},
    {"Koto", "Japan, from the Chinese zheng, around the 7th century.",
     "Court music (gagaku), later solo music; Yatsuhashi Kengyo set its classic tunings in the 17th century.",
     "Thirteen strings over movable bridges, plucked with finger picks; the left hand presses the strings to bend "
     "notes."},
    {"Oud", "The Middle East (Persia, the Arab world); the ancestor of the European lute.",
     "The lute's name comes from al-ud; central to Arabic, Turkish and Persian music.",
     "A fretless short neck, plucked with a long plectrum (risha); slides and the quarter tones of the maqam."},
    {"Santur", "Persia (Iran); a hammered dulcimer.",
     "Played for centuries in Persian classical music; relatives: the cimbalom, the Indian santoor.",
     "Many strings struck with light wooden hammers (mezrab); fast tremolos; strings ring on."},
    {"Shamisen", "Japan, 16th century, from the Okinawan sanshin.",
     "The voice of kabuki and bunraku theatre; the fast Tsugaru style is a modern solo music.",
     "Three strings, a skin top, struck and plucked with a large plectrum (bachi); a buzzing attack."},
    {"Sitar", "North India, 18th century; linked to the Persian setar.",
     "Ravi Shankar made it known worldwide; the Beatles used it.",
     "Plucked with a wire pick; curved frets, strings pulled sideways to bend notes; sympathetic strings ring "
     "along."},
    {"Steel pan", "Trinidad and Tobago, 1930s-40s.",
     "Grew from carnival bands beating on metal after skin drums were banned; tuned oil drums; the national instrument.",
     "Notes hammered into the drum's top, struck with rubber sticks; rolls for long notes."},
    // Percussion
    {"Timpani", "From the naker drums of the Middle East, brought to Europe in the Middle Ages.",
     "Cavalry drums with trumpets; in the orchestra since the 17th century; pedals to tune them since the late 19th century.",
     "Kettle drums tuned to notes, struck with felt mallets; one or two notes, rolls."},
    {"Glockenspiel", "Germany; the name means bell play.",
     "Small steel bars in the orchestra (Mozart's Magic Flute) and the marching band.",
     "Struck with hard mallets; bright, ringing notes."},
    {"Gamelan gong", "Indonesia: Java and Bali; the large hanging gong (gong ageng).",
     "The gong marks the end of the musical cycle; it is said to hold the gamelan's spirit.",
     "Struck with a padded beater, it hums for a long time."},
    {"Hand drum", "Many cultures: frame drums and goblet drums (the djembe, the darbuka).",
     "Hand drums are among the oldest instruments.",
     "Struck with the hand: bass in the middle, sharp slaps at the edge."},
    {"Log drum", "Africa, Melanesia, the Americas: a slit drum cut from a log.",
     "Used to send messages over long distances.",
     "Struck with sticks on the tongues or lips of the slit; two or more pitches."},
    {"Tabla", "North India, 18th century.",
     "The drum pair of Hindustani music; players learn spoken syllables (bols) for each stroke.",
     "A pair: the small wooden dayan tuned to the music, the metal bayan for bass that the wrist bends; fingers and "
     "palms."},
    {"Wood block", "China (the temple block); in the Western orchestra since the 20th century.",
     "Used to keep time in Buddhist chanting.", "Struck with a stick; a dry, short click."},
    {"Singing bowl", "The Himalayas: Tibet, Nepal.",
     "Bowls of bell bronze; now widely used in meditation and sound therapy.",
     "Struck with a padded mallet, or rubbed round the rim to make it sing; one long tone."},
    // Voices
    {"Choir", "Everywhere: singing together is as old as people.",
     "Church choirs of Europe shaped harmony and the classical tradition.",
     "Long vowels (aah) in chords; slow swells."},
    {"Male voice", "The low male voice (bass, baritone).",
     "From Gregorian chant to the male choirs of Wales and Georgia.",
     "Held vowels (ooo), slow lines; one voice or a chord."},
};

// Base name: "Koto (additive)" -> "Koto"; three names map to another base.
inline std::string_view infoBase(std::string_view name) noexcept
{
    if (name == "E-piano (FM 6)" || name == "DX piano" || name == "Electric piano (FM)")
    {
        return "Electric piano";
    }
    if (name == "FM brass" || name == "Brass (FM 6)")
    {
        return "Brass";
    }
    if (name.rfind("Classical guitar", 0) == 0)
    {
        return "Guitar";  // S5.57: the classical (Spanish) guitar is the Guitar's text
    }
    if (name == "Pan flute (additive)" || name == "Pan flute")
    {
        return "Pan flute";
    }
    if (const auto p = name.find(" ("); p != std::string_view::npos)
    {
        return name.substr(0, p);
    }
    return name;
}

// The info of a built-in instrument by name, nullptr when none.
inline const Info* infoOf(std::string_view name) noexcept
{
    const auto base = infoBase(name);
    for (const auto& i : infos)
    {
        if (i.name == base)
        {
            return &i;
        }
    }
    return nullptr;
}

// "Origin: …\nHistory: …\nPlayed: …" or empty.
inline std::string infoText(std::string_view name)
{
    const auto* i = infoOf(name);
    if (i == nullptr)
    {
        return {};
    }
    return "Origin: " + std::string(i->origin) + "\nHistory: " + std::string(i->history) +
           "\nPlayed: " + std::string(i->played);
}

// docs/Instruments.md (S7.21 J): per base instrument its presets, then the three texts; A–Z. `presets`: the built-in
// names (with variants), so this header stays free of the preset list.
template <class Names>
std::string infoMarkdown(const Names& presets)
{
    std::string md = "# Instruments\n\nWhere the built-in instruments come from, a line of history and how they are "
                     "normally played: the text the Notes tab shows under the natural range (Spec S7.21 B). Generated "
                     "from src/app/InstrumentInfo.h (`build/test_instruments --write docs/Instruments.md`); the test "
                     "T-S7.21-info checks that it matches.\n";
    std::vector<std::string_view> bases;
    for (const auto& i : infos)
    {
        bases.push_back(i.name);
    }
    std::sort(bases.begin(), bases.end());
    for (const auto base : bases)
    {
        const auto* i = infoOf(base);
        md += "\n## " + std::string(base) + "\n\n";
        std::string names;
        for (const auto& n : presets)
        {
            if (infoBase(n) == base)
            {
                names += (names.empty() ? "" : ", ") + std::string(n);
            }
        }
        md += "Presets: " + (names.empty() ? std::string("none") : names) + "\n\n";
        md += "- Origin: " + std::string(i->origin) + "\n- History: " + std::string(i->history) +
              "\n- Played: " + std::string(i->played) + "\n";
    }
    return md;
}

}  // namespace lmw::instruments
