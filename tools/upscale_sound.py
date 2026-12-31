#!/usr/bin/env python3
"""Adds the missing highs to the sound of the laserdisc of Battlestar Galactica with FlashSR.

Usage: upscale_sound.py VIDEO OUTPUT.wav --flashsr FOLDER --weights FOLDER

VIDEO    the video of the laserdisc
OUTPUT   the new sound, which goes into the disc file with: makedisc --sound OUTPUT.wav VIDEO
FOLDER   for --flashsr: a copy of https://github.com/jakeoneijk/FlashSR_Inference
         for --weights: the folder with student_ldm.pth, sr_vocoder.pth and vae.pth from
         https://huggingface.co/datasets/jakeoneijk/FlashSR_weights

It needs ffmpeg, and what FlashSR needs: Python with torch, and a graphics card to be fast.

The music of the flight over the planet is cut into pieces of 10 pictures, because the game can switch
between eight versions. FlashSR can't do much with a third of a second, so this program puts the pieces of
each version in order first, and back into their places afterwards. The sound keeps its length.

The original sound stays below --cutoff (8000 Hz). Above that there is mostly noise in the video. FlashSR
makes new highs there. They are an invention that fits to the music, not a restoration.
"""
import argparse
import pathlib
import subprocess
import sys
import wave

import numpy as np

RATE = 48000
PICTURE = RATE * 1001 / 30000     # samples for a picture
WINDOW = 245760                   # FlashSR works on 5.12 seconds
OVERLAP = 48000
# first picture, number of pictures, versions, pictures in a piece. The space battle and the landing are silent
PARTS = [(1, 2610, 1, 2610), (13051, 570, 1, 570), (13621, 7200, 8, 10)]


def read_sound(ffmpeg, name):
    raw = subprocess.run([ffmpeg, "-v", "error", "-nostdin", "-i", name, "-map", "0:a:0", "-ac", "2", "-ar", str(RATE),
                          "-f", "f32le", "-"], stdout=subprocess.PIPE, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).T.copy()


def tracks(length, first, delay):
    """The places of every continuous piece of music, as lists of (start, end)."""
    def place(picture):
        return min(max(int(round((picture + first) * PICTURE)) + delay, 0), length)
    for start, count, versions, piece in PARTS:
        for version in range(versions):
            yield [(place(start + (n * versions + version) * piece), place(start + (n * versions + version + 1) * piece))
                   for n in range(count // (versions * piece))]


def split(sound, cutoff):
    """The part of the sound above the cutoff. There is a soft change over a tenth of the cutoff."""
    spectrum = np.fft.rfft(sound, axis=-1)
    f = np.fft.rfftfreq(sound.shape[-1], 1 / RATE)
    gain = np.clip((f - cutoff * 0.95) / (cutoff * 0.1), 0, 1)
    return np.fft.irfft(spectrum * gain, sound.shape[-1], axis=-1)


class Model:
    def __init__(self, folder, weights, device, cutoff, seed):
        import functools
        import torch
        self.torch, self.device, self.cutoff, self.seed = torch, device, cutoff, seed
        torch.load = functools.partial(torch.load, map_location="cpu", weights_only=True)
        sys.path.insert(0, str(pathlib.Path(folder).resolve()))
        from FlashSR.FlashSR import FlashSR
        w = pathlib.Path(weights)
        self.model = FlashSR(str(w / "student_ldm.pth"), str(w / "sr_vocoder.pth"), str(w / "vae.pth")).eval().to(device)

    def __call__(self, window):
        self.torch.manual_seed(self.seed)
        with self.torch.no_grad():
            y = self.model(self.torch.from_numpy(window[None].astype(np.float32)).to(self.device), lowpass_input=True,
                           lowpass_cutoff_freq=self.cutoff)
        return y[0].float().cpu().numpy()


def improve(model, track):
    """Runs the model over a track in windows that overlap."""
    step = WINDOW - OVERLAP
    count = max(1, int(np.ceil((len(track) - OVERLAP) / step)))
    padded = np.zeros(count * step + OVERLAP)
    padded[:len(track)] = track
    fade = np.ones(WINDOW)
    fade[:OVERLAP] = np.sin(np.linspace(0, np.pi / 2, OVERLAP)) ** 2
    fade[-OVERLAP:] = fade[:OVERLAP][::-1]
    out, weight = np.zeros_like(padded), np.zeros_like(padded)
    for n in range(count):
        window = padded[n * step:n * step + WINDOW]
        level = np.abs(window).max()
        if level < 1e-4:
            continue
        y = np.asarray(model(window / level * 0.5), dtype=np.float64) * level * 2
        # the model can change the level a little
        body = split(window, 300) - split(window, model.cutoff * 0.8)
        same = split(y, 300) - split(y, model.cutoff * 0.8)
        y *= np.clip((body * same).sum() / max((same * same).sum(), 1e-9), 0.25, 4)
        out[n * step:n * step + WINDOW] += y * fade
        weight[n * step:n * step + WINDOW] += fade
    return (out / np.maximum(weight, 1e-3))[:len(track)]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("video")
    p.add_argument("output")
    p.add_argument("--flashsr", required=True, metavar="FOLDER")
    p.add_argument("--weights", required=True, metavar="FOLDER")
    p.add_argument("--cutoff", type=int, default=8000, help="Hz, normally 8000")
    p.add_argument("--level", type=float, default=1.0, help="of the new highs, normally 1.0")
    p.add_argument("--device", default="cuda")
    p.add_argument("--seed", type=int, default=0)
    p.add_argument("--ffmpeg", default="ffmpeg")
    p.add_argument("--first", type=int, default=2, help="frame of the video with picture 1. makedisc shows this number")
    p.add_argument("--delay", type=float, default=64.3, help="of the sound in ms. makedisc shows this number")
    a = p.parse_args()

    sound = read_sound(a.ffmpeg, a.video)
    model = Model(a.flashsr, a.weights, a.device, a.cutoff, a.seed)
    result = sound.astype(np.float64)
    # frame N of the video belongs to picture N - first + 1, and is shown one frame after the start of the sound
    lists = list(tracks(sound.shape[1], a.first, int(round(a.delay * RATE / 1000))))
    for n, places in enumerate(lists):
        track = np.concatenate([sound[:, s:e] for s, e in places], axis=1).astype(np.float64)
        middle = track.mean(axis=0)
        new = split(improve(model, middle), a.cutoff) * a.level
        track = track - split(track, a.cutoff) + new
        at = 0
        for s, e in places:
            result[:, s:e] = track[:, at:at + e - s]
            at += e - s
        print("%d of %d" % (n + 1, len(lists)), flush=True)

    peak = np.abs(result).max()
    if peak > 0.99:
        result *= 0.99 / peak
    with wave.open(a.output, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((result.T * 32767).round().astype("<i2").tobytes())
    print("Done: " + a.output)


if __name__ == "__main__":
    main()
