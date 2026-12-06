"""Select authored PAL XA files and channels from the campaign audio tables."""
import struct

# SCES-01625 0x80016a50, looping entries used by SetMood in the 45 scripts.
MOOD_TRACKS = ((1,0),(4,0),(5,0),(4,1),(1,1),(1,2),(4,2),(5,1),
               (3,0),(6,2),(6,0),(6,1),(3,1),(2,2),(2,0))

# SCES-01625 80016ebc reads eight pairs at 8003ff38. These use
# one-shot flags 0x1e, unlike the looping campaign streams (0x1f).
CUTSCENE_TRACKS = ((3,0),(2,0),(1,0),(2,1),(3,1),(1,1),(2,2),(1,2))


def radio_file(bank):
    if not 7 <= bank <= 108:
        raise ValueError(f"Invalid mission radio bank {bank}")
    return f"GPRAD{bank - 7:03}.XA"


def script_moods(script):
    def word(at):
        return struct.unpack_from("<I", script, at)[0]
    moods = {0}
    for i in range(struct.unpack_from("<H",script,4)[0]):
        event=word(word(16)+4*i)
        for j in range(script[event+3]):
            instruction=word(word(event+8)+4*j)
            if word(instruction)==31:
                moods.add(word(instruction+4))
    return sorted(moods)


def export_music(track, files, sounddir, moods):
    from presentation_assets import read_xa
    music = sounddir / "music"
    music.mkdir()
    for mood in moods:
        if 19 <= mood <= 26:
            bank,channel = CUTSCENE_TRACKS[mood-19]
            extent = files[f"MUSICXA/GPCUT{bank:03}.XA"]
        elif 0<=mood<len(MOOD_TRACKS):
            bank,channel = MOOD_TRACKS[mood]
            extent = files[f"MUSICXA/GPMUS{bank:02}.XA"]
        else:
            raise ValueError(f"Unknown authored PAL campaign soundtrack mood {mood}")
        (music / f"mood-{mood}.pcm").write_bytes(read_xa(track,extent,channel))
