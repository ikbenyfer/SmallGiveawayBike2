"""Stemmen voor de cutscenes van Small Giveaway Bike II (Kokoro, lokaal; zoals in deel 1).

Kokoro spreekt geen Nederlands: de stemmen zijn Engels, de ondertitels in het spel Nederlands.
Uitvoer: assets/voice/<sleutel>.mp3 (wordt gecommit; CI kan Kokoro niet draaien zonder het model te downloaden).

    <kit>/.venv/Scripts/python tools/voices/make_voices.py
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
KIT = os.environ.get('SGB_KOKORO', os.path.join(os.path.expanduser('~'), 'Downloads', 'zach', 'kit', 'models'))
OUT = os.path.join(ROOT, 'assets', 'voice')

# spreker -> (Kokoro-stem, snelheid)
SPK = {'gg': ('am_eric', 1.08), 'you': ('am_liam', 1.06), 'dre': ('am_fenrir', 1.05), 'nina': ('af_nova', 1.08),
       'vince': ('am_onyx', 0.98)}

LINES = [
    ('m1_01', 'gg', "Welcome to Big Giveaway City. This is your new town."),
    ('m1_02', 'gg', "And this is the Giveaway Bike Two. Built just for you."),
    ('m1_03', 'you', "Nice ride. So what's the job?"),
    ('m1_04', 'gg', "Pick up an order at Giveaway Burger and deliver it. On time!"),
    ('m2_01', 'dre', "Tonight we race. Three drivers, one lap around the city."),
    ('m2_02', 'dre', "Take the Kestrel. Follow the checkpoints. First one home wins."),
    ('m3_01', 'nina', "Rico took the crew's cash. He's driving a red Ardent."),
    ('m3_02', 'nina', "Box him in before he leaves town. Go, go, go!"),
    ('m4_01', 'nina', "Good work with Rico. But he wasn't working alone."),
    ('m4_02', 'nina', "Vince Jackpot wants every giveaway in this city for himself."),
    ('m4_03', 'nina', "Take the cash in that car to the bank. His people are after it. Don't wreck it!"),
    ('m5_01', 'gg', "Look at this. Fake posters. Free car at Jackpot. It's all a scam."),
    ('m5_02', 'gg', "Tear them down, on foot, before the whole city falls for it."),
    ('m6_01', 'nina', "Jackpot's money van runs the same loop every night."),
    ('m6_02', 'nina', "Ram it until it stops, grab the bag, and lose the cops."),
    ('m6_03', 'you', "That money goes back to the city."),
    ('m7_01', 'dre', "They know it was you. Jackpot is sending his boys to my garage."),
    ('m7_02', 'dre', "Here, a Hollis P9. Hold them off!"),
    ('m8_01', 'vince', "You're the kid with the bike? This city is mine."),
    ('m8_02', 'nina', "He's running in his gold Kestrel. This is it. Get him!"),
    ('end_01', 'gg', "It's over. Jackpot is locked up and the cash is back."),
    ('end_02', 'gg', "Big Giveaway City is giving again. To everyone."),
    ('end_03', 'you', "And me? I'm keeping the bike."),
]


def main():
    import numpy as np
    import soundfile as sf
    from kokoro_onnx import Kokoro
    os.makedirs(OUT, exist_ok=True)
    k = Kokoro(os.path.join(KIT, 'kokoro-v1.0.onnx'), os.path.join(KIT, 'voices-v1.0.bin'))
    for key, sp, text in LINES:
        out = os.path.join(OUT, key + '.mp3')
        if os.path.exists(out) and '--all' not in sys.argv:
            continue
        voice, speed = SPK[sp]
        a, sr = k.create(text, voice=voice, speed=speed, lang='en-us')
        a = np.asarray(a, dtype='float32')
        nz = np.nonzero(np.abs(a) > 0.01)[0]
        if len(nz):
            a = a[max(0, nz[0] - int(sr * 0.03)): min(len(a), nz[-1] + int(sr * 0.12))]
        a = a * (0.89 / (float(np.max(np.abs(a))) or 1.0))
        sf.write(out, a, sr, format='MP3', compression_level=0.75)
        print(key, sp, text, flush=True)


if __name__ == '__main__':
    main()
