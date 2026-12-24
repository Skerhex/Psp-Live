#!/usr/bin/env python3
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import packs as P

NAMES = """Grand Piano|Bright Piano|Electric Grand|Honky-tonk Piano|Electric Piano 1|Electric Piano 2|Harpsichord|Clavinet|
Celesta|Glockenspiel|Music Box|Vibraphone|Marimba|Xylophone|Tubular Bells|Dulcimer|
Drawbar Organ|Percussive Organ|Rock Organ|Church Organ|Reed Organ|Accordion|Harmonica|Tango Accordion|
Nylon Guitar|Steel Guitar|Jazz Guitar|Clean Guitar|Muted Guitar|Overdrive Guitar|Distortion Guitar|Guitar Harmonics|
Acoustic Bass|Finger Bass|Pick Bass|Fretless Bass|Slap Bass 1|Slap Bass 2|Synth Bass 1|Synth Bass 2|
Violin|Viola|Cello|Contrabass|Tremolo Strings|Pizzicato Strings|Orchestral Harp|Timpani|
String Ensemble 1|String Ensemble 2|Synth Strings 1|Synth Strings 2|Choir Aahs|Voice Oohs|Synth Voice|Orchestra Hit|
Trumpet|Trombone|Tuba|Muted Trumpet|French Horn|Brass Section|Synth Brass 1|Synth Brass 2|
Soprano Sax|Alto Sax|Tenor Sax|Baritone Sax|Oboe|English Horn|Bassoon|Clarinet|
Piccolo|Flute|Recorder|Pan Flute|Blown Bottle|Shakuhachi|Whistle|Ocarina|
Square Lead|Saw Lead|Calliope Lead|Chiff Lead|Charang Lead|Voice Lead|Fifths Lead|Bass + Lead|
New Age Pad|Warm Pad|Polysynth Pad|Choir Pad|Bowed Pad|Metallic Pad|Halo Pad|Sweep Pad|
Rain FX|Soundtrack FX|Crystal FX|Atmosphere FX|Brightness FX|Goblins FX|Echoes FX|Sci-fi FX|
Sitar|Banjo|Shamisen|Koto|Kalimba|Bagpipe|Fiddle|Shanai|
Tinkle Bell|Agogo|Steel Drums|Woodblock|Taiko Drum|Melodic Tom|Synth Drum|Reverse Cymbal|
Guitar Fret Noise|Breath Noise|Seashore|Bird Tweet|Telephone Ring|Helicopter|Applause|Gunshot""".replace('\n', '').split('|')
GROUPS = ['Piano', 'Mallet', 'Organ', 'Guitar', 'Bass', 'Strings', 'Ensembl', 'Brass',
          'Reed', 'Pipe', 'Lead', 'Pad', 'SynthFX', 'World', 'Perc', 'SFX']
assert len(NAMES) == 128


def main(sf2, out):
    A = P.A; A.ENC = os.environ.get('DSFL_ADPCM_ENC', '/tmp/adpcm_enc')
    bank = os.path.join(out, 'rompler', 'General MIDI')
    os.makedirs(bank, exist_ok=True)
    rep = []
    lines, total = P.sf2_bank(sf2, bank, pick=lambda n, b, p: b == 0,
                              name_fn=lambda n, b, p: '%03d %s' % (p + 1, NAMES[p]),
                              group_fn=lambda n, b, p: GROUPS[p // 8], report=rep, maxlen=4.0)
    lines.sort(key=lambda l: l[:3])
    P.write_bank(bank, lines, 'General MIDI (TimGM6mb)')
    print('\n'.join(rep)); print('General MIDI: %d instruments, %.1f MB' % (len(lines), total / 1e6))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else '/usr/share/sounds/sf2/TimGM6mb.sf2', sys.argv[2] if len(sys.argv) > 2 else '/tmp/libs')
