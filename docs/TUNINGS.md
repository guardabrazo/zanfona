# Hurdy-gurdy tunings (French vielle à roue)

Reference notes for the synth's string and tuning data. Every fact has a source
link. Anything not backed by a source is marked **unsourced**. Where sources
disagree, all versions are given.

## Octave notation: read this first

This file uses **scientific pitch notation**: C4 is middle C (MIDI 60) and A4 is
440 Hz. Sources use three different systems:

| System | Middle C | Open G/C chanterelle | Used by |
|---|---|---|---|
| Scientific (this file) | C4 | G4 | Wikipedia "Stringed instrument tunings", GurdyWorld, Cordiola |
| Helmholtz | c' | g' | Marcello Bono, Aquila, Savarez/cuerdaspulsadas, Cincinnati Early Music |
| French (do3 = middle C) | do3 | sol3 | fr.wikipedia, musimeca.fr (Camac section) |

Conversions: Helmholtz g' = G4, c' = C4, g = G3, c = C3, G = G2, C = C2,
d'' = D5. French sol3 = G4, do3 = C4, sol2 = G3, do2 = C3, sol1 = G2. The
French ↔ scientific mapping is inferred from the sources agreeing with each
other. For example, musimeca.fr gives one G/C vielle as "sol 3 / do 3 / sol 2 /
do 2 / sol 1" and a second as "C4 / G3 / C3 / G2"
([musimeca.fr](http://www.musimeca.fr/vielle.html)).

## String roles (terminology)

- **Chanterelles**: the melody strings. There are usually two, and they run
  through the keyboard (keybox), where tangents stop them
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy);
  [Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
- **Trompette**: "the highest-pitched drone string that features the buzzing
  bridge". The buzzing bridge is called the **chien**
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). Cordiola calls it
  "trompette ou corde du chien": the chien's buzz is adjusted with a peg on the
  tailpiece, and "les impulsions données par la manivelle accentuent cette
  vibration" (the crank's impulses strengthen the vibration). It is the
  rhythmic voice of the instrument
  ([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
- **Mouche**: "the drone string pitched a fourth or fifth below the trompette"
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy);
  [Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html)).
  Cordiola gives a different relation: "accordé à l'unisson ou à la tierce par
  rapport aux chanterelles" (in unison with the chanterelles, or a third from
  them) ([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
- **Petit bourdon**: "pitched an octave below the trompette"
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).
- **Gros bourdon**: "pitched an octave below the mouche"
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). Some sources tune it
  to the tonic instead (see the tables below).
- **Petite trompette**: no source found that defines this term or gives a pitch
  for it. **Unsourced:** the name is used for a second, higher-pitched trompette
  on instruments with more than one buzzing string. One related fact is
  sourced: Cordiola sells a "Trompette G4" option for G/C instruments, next to
  the C4 and G3 options
  ([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
- **Number of trompettes and chiens**: "One or more of the gut strings called
  'trompette' usually passes over a buzzing bridge called the 'chien'". Modern
  makers have increased the number of buzzing bridges on French instruments to
  "as many as four" ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).
  Mitch Gordon, on the hurdygurdy mailing list, describes a two-key setup with
  "either 2 trompettes" or a way to switch the trompette between C and D
  quickly ([Google Groups hurdygurdy](https://groups.google.com/g/hurdygurdy/c/7bx5rFqlp6s)).
- The standard French instrument has six strings: two melody strings and four
  drones ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).

## How the two keys are named

"G/C means the open melody note is a G, while D/G means the open melody note is
a D" ([GurdyWorld FAQ](https://gurdyworld.com/hurdy-gurdy-faqs/)). On a G/C
instrument the open chanterelle is G and the lower row of the keyboard plays a
C major scale ([GurdyWorld tuning guide](https://gurdyworld.com/gurdyblogs/tuning/);
[Altarwind](https://www.altarwind.com/hgtuning.html)). The drone strings are
tuned so that the instrument can play in more than one key by turning drones on
or off, "e.g., C and G, or G and D"
([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). "The Auvergnat G/C
gurdy is pitched a fourth higher than the Bourbonnais D/G gurdy"
([Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html)).
G/C is linked with Auvergne music and D/G with "dark snarly Berry/Bourbonnais
music" (Mitch Gordon,
[mail-archive](https://www.mail-archive.com/hurdygurdy@googlegroups.com/msg00850.html)).
In 1718 both the tuning "en sol" and the tuning "en ut" were already known in
France ([Universalis](https://www.universalis.fr/encyclopedie/vielle-a-roue/)).

## G/C ("auvergnat", also called "classique") tuning

### Pitches by source

| String | Bono | Wikipedia (Traditional / Altered) | GurdyWorld | Cordiola | Aquila | musimeca.fr (Barbe / Camac) |
|---|---|---|---|---|---|---|
| Chanterelle 1 | g' = G4 | G4 | G4 | G4 | g' = G4 | (not given) / sol3 = G4 |
| Chanterelle 2 | g' = G4 | G4 | G4 (or G3, "modern") | **G3** | g' = G4 | (not given) / sol3 = G4 |
| Trompette | c' or d' = C4 / D4 | C4 | C4 or D4 | C4 (options: G4, G3) | c' = C4 | C4 / do3 = C4 |
| Mouche | g = G3 | G3 | G3 | **G4** (see note) | g = G3 | G3 / sol2 = G3 |
| Petit bourdon | c = C3 | C3 | C3 | C3 | "C" (see note) | C3 / do2 = C3 |
| Gros bourdon | G = G2 | **C2** / G2 | G2 (or C2) | G2 or C2 | G = G2 | G2 / sol1 = G2 |

Sources:
[Marcello Bono](https://www.oocities.org/vienna/1045/strings/strings.html) ("Classical" tuning);
[Wikipedia, Stringed instrument tunings](https://en.wikipedia.org/wiki/Stringed_instrument_tunings)
("Traditional: (G4)G4 C4 G3 C3 C2"; "Altered Traditional: (G4)G4 C4 G3 C3 G2"; the strings are listed in reverse order);
[GurdyWorld](https://gurdyworld.com/gurdyblogs/tuning/);
[Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/);
[Aquila](https://aquilacorde.com/en/early-music-strings/hurdy-gurdy/);
[musimeca.fr](http://www.musimeca.fr/vielle.html).
The Savarez summary on cuerdaspulsadas agrees: "Chanterelles in g', trompette in
c', with the drones in c and G", at a' = 440
([cuerdaspulsadas](https://www.cuerdaspulsadas.com/2026/10/31/hurdy-gurdy-strings-aquila-savarez/)).
A mailing-list post gives the same drones: "trompette c, Petite burdon in C and
the gros burdon in G" ([Google Groups](https://groups.google.com/g/hurdygurdy/c/7bx5rFqlp6s)).

Where the sources disagree:
- **Chanterelle 2**: G4, in unison with chanterelle 1 (Bono, Wikipedia, Aquila,
  musimeca Camac), or G3, an octave lower (Cordiola; GurdyWorld calls this
  "modern"). Altarwind says the octave setup (g3 and g4) is its default
  ([Altarwind](https://www.altarwind.com/hgtuning.html)).
- **Gros bourdon**: G2 in most sources. C2 appears in Wikipedia's "Traditional"
  row and as an alternative in GurdyWorld and Cordiola.
- **Mouche**: G3 in every source except Cordiola, which prints "Mouche G4".
  Cordiola suggests gauge BRH 109 for that mouche, which is its gauge for a G3
  trompette, while its G4 trompette uses BRH 68–74. So "G4" may be a misprint
  for G3 (our inference, not confirmed).
- **Aquila's petit bourdon "C"**: in strict Helmholtz notation "C" is C2, which
  would put it below the gros bourdon "G" (G2). Aquila also writes the D/G
  drones as "D3" and "D2", so its notation is not consistent. C3 matches every
  other source.

### Which strings are played together, and switching keys

- **Playing in C** on a G/C instrument: trompette on c' (C4), petit bourdon
  (C3) on. **Playing in G**: gros bourdon (G2) on, and the trompette is raised
  to D, usually with a capo (capodastre) on the trompette. "Le petit et le gros
  bourdon ne sont donc jamais utilisés ensemble" (the petit and gros bourdon are
  never used together). "La mouche (sol) est rarement utilisée mais peut l'être
  dans les 2 tonalités" (the mouche, in G, is rarely used but works in both
  keys) ([musimeca.fr](http://www.musimeca.fr/vielle.html)).
- Bono gives nearly the same rule, but includes the mouche. Key of C:
  chanterelles, "Trompette in c' Mouche and Petit Bourdon". Key of G:
  chanterelles, "Trompette in d', Mouche and Gros Bourdon"
  ([Marcello Bono](https://www.oocities.org/vienna/1045/strings/strings.html)).
- GurdyWorld: "it is traditional to use only 1 drone and 1 trompette at a time
  with the melody strings", and "The mouche is often not used"
  ([GurdyWorld](https://gurdyworld.com/gurdyblogs/tuning/)).
- Other ways players handle the change: two trompettes, or a quick switch of
  the trompette between C and D (Mitch Gordon,
  [Google Groups](https://groups.google.com/g/hurdygurdy/c/7bx5rFqlp6s)). One
  blogger fits capos on both the chien string and the petit bourdon, or uses
  two petits bourdons, one in C and one in D
  ([vielle.over-blog.com](https://vielle.over-blog.com/2020/03/capodastre-pour-vielle-a-roue.html)).
- Mechanically, drones are disengaged by lifting the string off the wheel. The
  instruction sheet for a three-string diatonic hurdy-gurdy says "The drone
  strings can be temporarily disengaged if only the melody is wanted"
  ([instructions PDF](https://cdn.shopify.com/s/files/1/3102/6790/files/Hurdy-Gurdy-Instructions.pdf)).

## D/G ("bourbonnais") tuning

### Pitches by source

| String | Bono | Wikipedia (Bourbonnais / Altered) | GurdyWorld | Cordiola | Aquila |
|---|---|---|---|---|---|
| Chanterelle 1 | d'' = D5 | D5 | D5 | D5 | d'' = D5 |
| Chanterelle 2 | d' = D4 | D4 | D4 | D4 | d' = D4 |
| Trompette | d' = D4 | D4 | D4 | D4 (option: G3) | d' = D4 |
| Mouche | g or a = G3 / A3 | G3 / **A3** | G3 | **G4** (see the G/C note) | g = G3 |
| Petit bourdon | d = D3 | D3 | D3 | D3 (or D2) | "D3" |
| Gros bourdon | D or G = D2 / G2 | **D2** / G2 | G2 (or D2) | G2 | "D2" |

Sources: [Bono](https://www.oocities.org/vienna/1045/strings/strings.html);
[Wikipedia](https://en.wikipedia.org/wiki/Stringed_instrument_tunings)
("Bourbonnais: (D5)D4 D4 G3 D3 D2"; "Altered Bourbonnais: (D5)D4 D4 A3 D3 G2");
[GurdyWorld](https://gurdyworld.com/gurdyblogs/tuning/);
[Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/);
[Aquila](https://aquilacorde.com/en/early-music-strings/hurdy-gurdy/).
Savarez/cuerdaspulsadas: "Chanterelles in d'' and d', trompette in d', with the
drones in d and G"
([cuerdaspulsadas](https://www.cuerdaspulsadas.com/2026/10/31/hurdy-gurdy-strings-aquila-savarez/)).
Cincinnati Early Music says the D/G chanterelles are "tuned to d and d, often to
d and d' (an octave higher)". It also notes that the D/G trompette, "normally
d'", can be lowered to c' to match G/C tuning
([Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html)).
Altarwind lists three chanterelle options: unison d4, "high" octave d4 + d5
(for experienced players), and "low" octave d3 + d4
([Altarwind](https://www.altarwind.com/hgtuning.html)).

Nigel Eaton's own setup: "Tuning is as a d french tuning but with a G gros
bourdon d chanters in octaves, d trompette, g mouche, g bass drone"
([Klof Magazine, 2022](https://klofmag.com/2022/08/nigel-eaton-great-north-wood/)).

Where the sources disagree: the gros bourdon is D2 or G2, and the mouche is G3
or A3 (Cordiola prints G4).

### Which strings are played together

Bono, for the keys of D and G: "1st & 2nd Chanterelle, Trompette and Petit
Bourdon". The mouche and gros bourdon "are seldom used"
([Bono](https://www.oocities.org/vienna/1045/strings/strings.html)). No source
found gives a separate D/G rule for switching between D and G.
**Unsourced:** by analogy with G/C, use the petit bourdon (D) for D, and the
gros bourdon (G2) with the mouche for G.

## Keyboard

- **Number of keys**: "Most contemporary hurdy-gurdies have 24 keys that cover
  a range of two chromatic octaves"
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). Cordiola gives
  **23** keys ("au nombre de 23 (soit 2 octaves) pour une vielle soprane")
  ([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
  musimeca.fr describes one instrument as "de sol à fa de 22 touches (au lieu
  des 23 habituelles)" (22 keys, G to F, instead of the usual 23), and a Camac
  kit with only 19 keys ([musimeca.fr](http://www.musimeca.fr/vielle.html)).
  GurdyWorld: typically 2 octaves, but anywhere from 1 to 3
  ([GurdyWorld FAQ](https://gurdyworld.com/hurdy-gurdy-faqs/)).
- **Range**: fr.wikipedia's infobox gives "sol3 à sol5 (vielle sol-do), ré4 à
  ré6 (vielle ré-sol)" in French notation. In scientific notation that is
  **G4–G6** for G/C and **D5–D7** for D/G; the D/G range is measured on the
  upper chanterelle, D5
  ([fr.wikipedia](https://fr.wikipedia.org/wiki/Vielle_%C3%A0_roue)).
- **Semitone per key, two rows**: the keyboard is chromatic. On G/C the lower
  row is "all like the white keys on a piano" and the upper row like the black
  keys ([Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html);
  [GurdyWorld](https://gurdyworld.com/gurdyblogs/tuning/)). On a hurdy-gurdy the
  colours are reversed: the diatonic keys are black and the semitone keys are
  white ([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
  On D/G the lower-row keys are "e, f#, g, a, b, c, d, e, f#, g, a, b, c"
  ([Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html)),
  and "The D/G tuning places the F# on the bottom row, and the F on the top row"
  ([GurdyWorld](https://gurdyworld.com/gurdyblogs/tuning/)). Altarwind notes
  that chromatic key #10 can be set to either F or F# on C/G (C or C# on D/G)
  ([Altarwind](https://www.altarwind.com/hgtuning.html)).
- **First key**: the keys are chromatic semitones up from the open string, so
  key 1 is G#4/A♭4 (upper row) and key 2 is A4 (first lower-row key) on G/C. On
  D/G, key 1 is D#/E♭ and key 2 is E. These follow from the sources above
  ("chromatic", lower row starting e on D/G, range G4–G6) but are derived, not
  quoted.
  Key *n* sounds open + *n* semitones: 24 keys reach G6 (MIDI 91), 23 keys reach
  F#6 (MIDI 90). On D/G both chanterelles are stopped by the same key, so each
  key sounds an octave pair (Dn+n and Dn+12+n). **Unsourced:** whether the two
  chanterelles get separate tangents on every key depends on the maker.
- **Temperament**: equal temperament is now the most common. The tangents can
  be adjusted to tune individual notes
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).

## Sympathetic strings (brief)

They are optional: "generally guitar or banjo B strings"
([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). Cordiola says they are
"sometimes" added on the soundboard
([Cordiola](https://www.cordiola.fr/les-fiches-conseil/organologie-de-la-vielle-a-roue/)).
One documented G/C instrument (André Barbe) has four 0.30 mm sympathetic
strings "accordées au sol des chanterelles" (tuned to the G of the
chanterelles) ([musimeca.fr](http://www.musimeca.fr/vielle.html)).
fr.wikipedia places them under the drones
([fr.wikipedia](https://fr.wikipedia.org/wiki/Vielle_%C3%A0_roue)).

## Other variants (one line each)

- **Hungarian tekerő (tekerőlant)**: usually two drones (sometimes three) and
  one or two chromatic melody strings. The buzz is controlled entirely by the
  wrist, with a wedge called the *recsegőék*
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). GurdyWorld names
  **E/A** as the tekerő tuning
  ([GurdyWorld FAQ](https://gurdyworld.com/hurdy-gurdy-faqs/)). A Wikipedia
  talk-page comment (weak source) gives A–E–A: chanter E, drones A
  ([Talk:Hurdy-gurdy](https://en.wikipedia.com/wiki/Talk:Hurdy-gurdy)).
- **Swedish vevlira**: revived in the 20th century from historical examples.
  It is "usually diatonic, but has been extended with a chromatic range", with
  the extra keys below the diatonic range
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).
- **Spanish zanfona**: usually in C major, with the melody strings in unison on
  G above middle C (G4) and drones one and two octaves below middle C
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).

## Wheel speed and the coup de poignet

- **Wheel speed**: "a speed of approximately one turn per second is close enough
  until you find your own speed". The right speed "varies according to the
  diameter of the wheel", and "the intensity of the sound increases with wheel
  velocity" (three-string diatonic hurdy-gurdy instructions, publisher not
  named in the document;
  [PDF](https://cdn.shopify.com/s/files/1/3102/6790/files/Hurdy-Gurdy-Instructions.pdf)).
  A lower-authority parts site gives 60–120 rpm overall and 60–90 rpm (1–1.5
  rev/s) as typical ([bomwiki](https://bomwiki.com/item/hurdy-gurdy/); treat
  with caution). The crank turns the wheel directly, 1:1 with no gearing
  ([GurdyWorld](https://gurdyworld.com/gurdyblogs/what-is-the-hurdy-gurdy-a-complete-introduction/)).
  Wheel speed changes volume, not pitch
  ([GurdyWorld FAQ](https://gurdyworld.com/hurdy-gurdy-faqs/)).
- **How the chien buzzes**: when the wheel turns "regularly and not too fast",
  the pressure on the string holds the bridge down. "When the wheel is
  accelerated, one foot of the bridge lifts from the soundboard" and buzzes
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)).
- **Coup de poignet** (also called "détaché"): a stroke of the crank that makes
  the trompette buzz
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy);
  [fr.wikipedia](https://fr.wikipedia.org/wiki/Vielle_%C3%A0_roue)). "More
  accomplished players are able to achieve six, eight, or even twelve buzzes
  within one turn of the wheel"
  ([Wikipedia](https://en.wikipedia.org/wiki/Hurdy-gurdy)). Cincinnati Early
  Music describes the technique as including "about eight separate movements to
  produce eight different buzzing effects"
  ([Cincinnati Early Music](https://www.cincinnatiearlymusic.com/hurdy_gurdy.html)).
  The opening chapters of Michel Corrette's method *La Belle Vielleuse*
  cover turning the wheel and the coup de poignet
  ([dicteco](https://dicteco.huma-num.fr/fr/pdffile/44885)). At 1 turn/s, 6–12
  coups per turn would mean about 6–12 buzz onsets per second (our arithmetic,
  not from a source).

## Sources not found online

The task asked for Michèle Fromenteau, Denis Siorat and Wolfgang Weichselbaumer.
No tuning tables from them were found in searchable online form. Siorat and
Weichselbaumer appear only as names of important makers
([Würzburg infotext](https://www.musikwissenschaft.uni-wuerzburg.de/fileadmin/04070000/Instrumentensammlung/Instrumente/R20_Drehleier/Drehleiern-Infotext.pdf)).
For Nigel Eaton, only his own D-based setup was found (see above). Their
printed methods would be the next sources to check.

## Data tables

MIDI note numbers use C4 = 60. "Default" is a suggested patch state built from
the playing rules above (musimeca.fr, Bono, GurdyWorld). The defaults are a
design choice, not a historical fact.

### G/C (open chanterelle G4; playing in C)

| String | Pitch | MIDI | Role | Default |
|---|---|---|---|---|
| chanterelle_1 | G4 | 67 | melody (keyed) | on |
| chanterelle_2 | G4 (alt G3 = 55) | 67 | melody (keyed), unison or octave | on |
| trompette | C4 (D4 = 62 for playing in G) | 60 | buzzing drone over chien | on |
| mouche | G3 | 55 | drone, 4th/5th below trompette | off |
| petit_bourdon | C3 | 48 | drone, octave below trompette | on (key C) |
| gros_bourdon | G2 (alt C2 = 36) | 43 | drone, octave below mouche | off (on for key G) |

Key G preset: petit_bourdon off, gros_bourdon on, trompette moved to D4 (62),
mouche optional. Keyboard: key *n* = 67 + *n*; 24 keys reach 91 (G6).

### D/G (open chanterelles D5/D4; playing in D)

| String | Pitch | MIDI | Role | Default |
|---|---|---|---|---|
| chanterelle_1 | D5 | 74 | melody (keyed), high octave | on |
| chanterelle_2 | D4 | 62 | melody (keyed) | on |
| trompette | D4 | 62 | buzzing drone over chien | on |
| mouche | G3 (alt A3 = 57) | 55 | drone | off |
| petit_bourdon | D3 (alt D2 = 38) | 50 | drone, octave below trompette | on |
| gros_bourdon | G2 (alt D2 = 38) | 43 | drone | off |

Key G preset (**unsourced**, by analogy with G/C): gros_bourdon and mouche on.
Keyboard: key *n* = open + *n* on each chanterelle; 24 keys reach D6 (86) and
D7 (98).
