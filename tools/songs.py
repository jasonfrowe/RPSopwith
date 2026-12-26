"""The songs, for gen_music.py: what was sung and marched to in the war the game is about, for a regimental band. All are in the public domain.

  Title        It's a Long Way to Tipperary (Jack Judge and Harry Williams, 1912)
  Bogey        Colonel Bogey (Kenneth Alford, 1914)
  Armentieres  Mademoiselle from Armentieres (sung from 1915 on)
  Garryowen    Garryowen, the Irish regiments' (18th century)
  Win          the end of Tipperary, by everybody
  Over         the same, by one horn

The missions' three take turns. The arrangements were made for this; no synthesizers, please: cornets, piccolo, horns off the beat, a tuba on it, drums.

A song is sections, played in order; the parts of a section play at once.

  chords  a bar each, between |
  lead    a tune: note:sixteenths, r for a rest; bars between |
  two     the second voice: "twin" (a harmony under the lead), "echo" (the lead again, three sixteenths late),
          or bars' patterns, taken in turn: then the arpeggio's channel plays the fifth over it
  pad     the chord, held: the default where there's a tune. pad="" for none
  arp     patterns of 1 to 6, the chord's notes from its root up, on the channel the fifth would have
  counter or a second tune there, under the lead; or "octave": the piccolo, over the lead
  bass    patterns too. In a pattern, a character is a sixteenth: R root, O its octave, 5 fifth, 3 third,
          a a step up to the next chord's root, - hold, . rest
  kit     two lines: K kick, S snare, s a soft one, T M L toms / h hat, o open, r bell, C crash. Either may be a list, a bar each
  fill    the kit of the section's last bar
  ins     instruments, by part
  speed   frames a sixteenth: 5 is 180 beats a minute, 6 is 150, 7 is 129. A pair swings
  bar     sixteenths in a bar, if not 16
"""
NONE = "." * 16
CRASH = "C" + "." * 15
ROLL = "S.ssS.ssSsssSsss"
STREET = ["K...S.s.K.s.S.ss", "K.s.S.s.K.s.SsSs"]     # bass drum and snare, marching
SOFT = ["K...s...K...s.s.", "K...s...K.s.s.s."]
TUBA = ["R...5...R...5...", "R...5...R...a..."]
PAH = "..x-..x-..x-..x-"                               # the horns, off the beat
BAND = dict(lead="brass", two="horn", bass="roundbass", pad="horn", arp="flute")
OFFBEAT = dict(pad=5)

# ---- The title: Tipperary, in B flat. Two beats of "To Tipperary" are a bar of eight eighths
VERSE = ("Bb4:2 D5:2 C5:2 Bb4:2 G4:2 F4:2 D4:2 Eb4:2|F4:2 G4:2 F4:2 D4:2 F4:6 r:2|Bb4:2 D5:2 C5:2 Bb4:2 G4:2 F4:2 D4:2 F4:2|A4:2 Bb4:2 A4:2 E4:2 A4:6 r:2|"
         "Bb4:2 D5:2 C5:2 Bb4:2 G4:2 F4:2 D4:2 F4:2|A4:2 Bb4:2 A4:2 E4:2 A4:6 C5:2|D5:2 C5:2 Bb4:2 A4:2 C5:2 Bb4:2 C5:2 D5:2|A4:2 G4:2 A4:2 Bb4:2 C5:4 D4:2 Eb4:2")
HEART = "D5:4 D5:4 D5:2 Bb4:2 C5:2 Bb4:2|G4:8 F4:4 Bb4:4|D5:4 Bb4:8 C5:4|Bb4:10 r:2 "
CHORUS = ("F4:4 F4:6 F4:2 G4:2 A4:2|Bb4:4 D5:8 D5:2 C5:2|Bb4:4 G4:8 Bb4:4|F4:10 r:2 Bb4:2 D4:2|F4:4 F4:6 F4:2 G4:2 A4:2|Bb4:4 D5:8 Bb4:2 B4:2|C5:4 G4:4 A4:4 Bb4:4|C5:12 r:4|"
          "F4:4 F4:8 G4:2 A4:2|Bb4:4 D5:8 r:4|Eb5:4 G4:4 Bb4:4 C5:4|D5:10 r:2 Bb4:2 C5:2|" + HEART)
VERSE_C = "Bb|Bb Bb Bb F7|Bb|A7 A7 Dm F7|Bb|A7 A7 Dm F7|D7 D7 Gm Gm|C7 C7 F7 F7"
HEART_C = "Bb|C7 C7 Bb Bb|Gm Gm C7 F7|Bb"
CHORUS_C = "Bb|Bb|Eb|Bb|Bb|Bb Bb Bb G7|C7|F7|Bb|Bb|Eb Eb Eb F7|D7 D7 D7 Bb|" + HEART_C
TITLE = dict(speed=7, loop=1, ins=BAND, sections=[
    dict(chords="F7|F7", pad="", lead="", bass=[NONE], kit=["K...S...K.s.SsSs", NONE], fill=[ROLL, NONE]),
    dict(chords=VERSE_C, pad=PAH, mix=OFFBEAT, ins=dict(lead="reed"), bass=TUBA, kit=[SOFT, NONE], fill=[ROLL, NONE], lead=VERSE),
    dict(chords=CHORUS_C, pad=PAH, mix=OFFBEAT, two="twin", bass=TUBA, kit=[STREET, NONE], fill=[ROLL, NONE], lead=CHORUS + "D4:2 Eb4:2"),
    dict(chords=CHORUS_C, pad=PAH, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA, kit=[STREET, CRASH], fill=[ROLL, NONE], lead=CHORUS + "r:4")])

# ---- Colonel Bogey, in G: whistled, then the band
BOGEY = ("D5:2 B4:1 r:7 B4:2 C5:2 D5:2|B5:1 r:3 B5:1 r:3 G5:8|D5:2 B4:1 r:7 B4:2 C5:2 B4:2|D5:1 r:3 D5:1 r:3 C5:8|C5:2 A4:1 r:7 A4:2 B4:2 C5:2|D5:2 B4:1 r:7 B4:2 C#5:3 B4:1|"
         "A4:2 D5:1 r:3 B4:2 C#5:2 A4:1 r:3 E5:2|D5:16|D5:2 B4:1 r:7 B4:2 C5:2 D5:2|B5:1 r:3 B5:1 r:3 G5:8|D5:2 B4:1 r:7 B4:2 C5:2 B4:2|D5:1 r:3 D5:1 r:3 C5:8|"
         "C5:2 A4:1 r:7 E5:2 F#5:2 E5:2|G5:2 D5:1 r:7 D5:2 C5:2 B4:2|A4:2 E5:4 G4:2 F#4:2 D5:4 F#5:2|G5:8 ")
BOGEY_C = "G|G|G|G G D7 D7|D7|G G G Em|D D A7 A7|D7|G|G|G|G G D7 D7|D7|G|Am Am D7 D7|G"
GROUCH = ("G5:6 F#5:2 E5:1 Eb5:1 r:1 E5:1 D5:3 C5:1|B4:12 Bb4:3 B4:1|E5:4 Eb5:3 E5:1 G5:4 E5:4|Bb5:12 r:2 Bb5:2|B5:6 A5:2 G5:1 F#5:1 r:1 E5:1 Eb5:3 E5:1|"
          "A5:8 r:2 C6:2 B5:3 A5:1|G5:4 F#5:3 E5:1 B5:4 F#5:3 G5:1|E5:8 D5:8")
COLONEL = dict(speed=7, loop=1, ins=BAND, sections=[
    dict(chords="D7|D7", pad="", lead="D5:1 r:1 D5:1 E5:1 D5:2 D5:1 E5:1 D5:8|r:16", bass=[NONE], kit=[NONE, NONE], fill=[ROLL, NONE]),
    dict(chords=BOGEY_C, pad="", ins=dict(lead="flute"), bass=TUBA, kit=["K...s...K...s...", NONE], fill=[ROLL, NONE], lead=BOGEY + "r:8"),
    dict(chords=BOGEY_C, pad=PAH, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA, kit=[STREET, NONE], fill=[ROLL, NONE], lead=BOGEY + "r:3 B4:1 B4:3 B4:1"),
    dict(chords="Em|Em|Em|C7|Em Em Em B7|Am|Em Em B7 B7|Em Em D7 D7", pad=PAH, mix=OFFBEAT, two="twin", bass=["R...R...R...R..."], kit=[STREET, NONE], fill=[ROLL, NONE], lead=GROUCH),
    dict(chords=BOGEY_C, pad=PAH, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA, kit=[STREET, CRASH], fill=[ROLL, NONE], lead=BOGEY + "r:8")])

# ---- Six eighths: twelve sixteenths to the bar, two beats
REST6, JIG = "." * 12, ["K...s.S...s.", "K...s.S.sSss"]
JIG_SOFT, ROLL6 = ["K.....s...s."], "S.sS.sSssSss"
TUBA6, PAH6 = ["R-----5-----", "R-----5---a-"], "....x-....x-"
MADEMOISELLE = ("F4:1 r:1 F4:1 r:1 F4:1 r:1 F4:1 r:3 F4:1 r:1|F4:1 r:3 F4:1 r:1 F4:5 r:1|E4:9 r:1 F4:2|G4:9 r:1 C4:2|G4:1 r:1 G4:1 r:1 G4:1 r:1 G4:1 r:3 G4:1 r:1|"
                "G4:1 r:3 G4:1 r:1 G4:5 r:1|F4:9 r:1 G4:2|A4:11 r:1|C5:2 C5:2 C5:2 C5:3 r:1 A4:2|Bb4:3 r:1 Bb4:2 Bb4:3 r:1 G4:2|A4:2 A4:2 A4:2 A4:3 r:1 F4:2|"
                "G4:3 r:1 E4:2 C4:5 r:1|C5:3 r:1 D5:2 C5:3 r:1 Bb4:2|A4:5 r:1 G4:5 r:1|F4:12|r:12")
MADEMOISELLE_C = "F|F|C7|C7|C7|C7|F|F|F|C7|F Dm|C7|F Bb|F C7|F|F"
ARMENTIERES = dict(speed=5, bar=12, loop=1, ins=BAND, sections=[
    dict(chords="F|C7", pad="", lead="", bass=TUBA6, kit=[JIG, REST6], fill=[ROLL6, REST6]),
    dict(chords=MADEMOISELLE_C, pad=PAH6, mix=OFFBEAT, ins=dict(lead="reed"), bass=TUBA6, kit=[JIG_SOFT, REST6], fill=[ROLL6, REST6], lead=MADEMOISELLE),
    dict(chords=MADEMOISELLE_C, pad=PAH6, mix=OFFBEAT, two="twin", bass=TUBA6, kit=[JIG, REST6], fill=[ROLL6, REST6], lead=MADEMOISELLE),
    dict(chords=MADEMOISELLE_C, up=2, pad=PAH6, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA6, kit=[JIG, REST6], fill=[ROLL6, REST6], lead=MADEMOISELLE)])

GARRY_A = ("B4:2 A4:2 G4:2 F#4:2 E4:2 D4:2|F#4:2 G4:2 F#4:2 F#4:2 D5:2 C#5:2|B4:2 A4:2 G4:2 F#4:2 E4:2 D4:2|E4:2 F#4:2 E4:2 E4:2 D5:2 C#5:2|B4:2 A4:2 G4:2 F#4:2 E4:2 D4:2|"
           "F#4:2 G4:2 F#4:2 F#4:4 G4:2|A4:2 B4:2 C#5:2 D5:2 A4:2 F#4:2|E4:2 F#4:2 E4:2 E4:4 ")
GARRY_B = ("A4:4 F#4:2 A4:4 F#4:2|A4:4 F#4:2 A4:2 D5:2 C#5:2|B4:4 G4:2 B4:4 G4:2|B4:4 G4:2 B4:4 C#5:2|D5:4 E5:2 F#5:4 E5:2|D5:2 C#5:2 B4:2 A4:2 F#4:2 G4:2|"
           "A4:2 B4:2 C#5:2 D5:2 A4:2 F#4:2|E4:2 F#4:2 E4:2 E4:4 ")
GA_C, GB_C = "G D|D|G D|A|G D|D|A D|A", "D|D|G|G|D A|G D|A D|A"
FIFE = dict(ins=dict(lead="flute"), up=12, pad="", bass=[REST6], kit=[JIG, REST6], fill=[ROLL6, REST6])
FULL = dict(pad=PAH6, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA6, kit=[JIG, REST6], fill=[ROLL6, REST6])
GARRYOWEN = dict(speed=5, bar=12, loop=1, ins=BAND, sections=[
    dict(chords="D|D", pad="", lead="r:12|r:10 D5:1 C#5:1", bass=[REST6], kit=[JIG, REST6], fill=[ROLL6, REST6]),
    dict(chords=GA_C, lead=GARRY_A + "D5:1 C#5:1", **FIFE), dict(chords=GA_C, lead=GARRY_A + "F#4:1 G4:1", **FIFE),
    dict(chords=GB_C, lead=GARRY_B + "F#4:1 G4:1", **FIFE), dict(chords=GB_C, lead=GARRY_B + "D5:1 C#5:1", **FIFE),
    dict(chords=GA_C, lead=GARRY_A + "D5:1 C#5:1", **FULL), dict(chords=GA_C, lead=GARRY_A + "F#4:1 G4:1", **FULL),
    dict(chords=GB_C, lead=GARRY_B + "F#4:1 G4:1", **FULL), dict(chords=GB_C, lead=GARRY_B + "D5:1 C#5:1", **FULL)])

# ---- Once: "...but my heart's right there"
WIN = dict(speed=7, loop=0, ins=BAND, sections=[
    dict(chords=HEART_C + "|Bb", pad=PAH, mix=OFFBEAT, two="twin", counter="octave", bass=TUBA, kit=[STREET, CRASH], fill=["K...............", CRASH], lead=HEART + "F4:4|Bb4:16")])
OVER = dict(speed=11, loop=0, ins=dict(BAND, lead="horn"), sections=[
    dict(chords=HEART_C, pad="x---------------", bass=["R---------------"], kit=[NONE, NONE], fill=["K...............", NONE], lead=HEART + "r:4")])

SONGS = dict(Title=TITLE, Bogey=COLONEL, Armentieres=ARMENTIERES, Garryowen=GARRYOWEN, Win=WIN, Over=OVER)
