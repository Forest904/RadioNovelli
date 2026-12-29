"""Replay monotonic PCM delivery times against the Web Radio buffer."""
from collections import deque

PROFILE = "web-1"
LABELS = {
    "excellent": "Eccellente", "good": "Buona", "risk": "A rischio",
    "unstable": "Instabile", "unsupported": "Incompatibile",
    "unknown": "Verifica inconcludente", "missing": "Non verificata",
    "expired": "Verifica scaduta", "queued": "In coda", "running": "In analisi",
}
GREEN = ("excellent", "good")
ACTIVE = ("queued", "running")


class Buffer:
    def __init__(self, rate):
        self.rate = rate
        self.reserve = self.now = self.area = self.played = 0
        self.minimum = float("inf")
        self.target = 1
        self.started = self.last = None
        self.playing = False
        self.gaps = 0
        self.timeout = False

    def advance(self, now, frames=0):
        dt = now - self.now
        if self.playing:
            used = min(dt, self.reserve)
            self.area += used * (self.reserve - used / 2)
            self.played += used
            self.reserve -= used
            self.minimum = min(self.minimum, self.reserve)
            if self.reserve <= 1e-9:
                self.playing = False
                self.gaps += 1
                self.target = min(4, self.target + 1)
        self.now = now
        if ((self.started is None and now > 22) or
                (self.last is not None and now - self.last > 8)):
            self.timeout = True
        if frames:
            if self.last is None and now >= 8:
                self.target = 3
            self.last = now
            self.reserve = min(288000 / self.rate, self.reserve + frames / self.rate)
            if not self.playing and self.reserve + 1e-9 >= self.target:
                self.playing = True
                if self.started is None:
                    self.started = now

    def metrics(self):
        return dict(start=self.started, gaps=self.gaps, timeout=self.timeout,
                    minimum=round(self.minimum, 4) if self.played else 0,
                    mean=round(self.area / self.played, 3) if self.played else 0,
                    buffering=round(self.now - self.started - self.played, 3)
                    if self.started is not None else 0)


def classify(normal, stress):
    if (normal["timeout"] or normal["gaps"] >= 2 or normal["buffering"] >= 3):
        return "unstable"
    if normal["gaps"] or stress["gaps"] or stress["timeout"] or stress["start"] is None:
        return "risk"
    if normal["minimum"] >= .75 and stress["minimum"] >= .4:
        return "excellent"
    if normal["minimum"] >= .5 and stress["minimum"] >= .2:
        return "good"
    return "risk"


class Simulation:
    def __init__(self, rate=48000):
        self.normal, self.stress = Buffer(rate), Buffer(rate)
        self.pending = deque()
        self.delivery = self.sample = self.pause = 0
        self.chart = []

    def advance(self, now, frames=0):
        # Apply queued deliveries and sample both curves at exact quarter seconds.
        while min(self.sample, self.pending[0][0] if self.pending else float("inf")) <= now:
            if self.pending and self.pending[0][0] <= self.sample:
                when, count = self.pending.popleft()
                self.stress.advance(when, count)
            else:
                self.normal.advance(self.sample)
                self.stress.advance(self.sample)
                self.chart.append([round(b.reserve * 1000) if b.playing else
                                   (-1 if b.started is not None else 0)
                                   for b in (self.normal, self.stress)])
                self.sample += .25
        if frames:
            self.pause = max(self.pause, now - (self.normal.last or now))
            # Ordered delivery, catch up at at most twice playback speed.
            due = now + (int(now * 10) * 73 % 151) / 1000
            self.delivery = max(due, self.delivery + frames / (2 * self.normal.rate))
            if self.delivery >= 15 and self.delivery % 15 < .5:
                self.delivery += .5 - self.delivery % 15
            if 40 <= self.delivery < 40.75:
                self.delivery = 40.75
            self.pending.append((self.delivery, frames))
        self.normal.advance(now, frames)
        self.stress.advance(now)

    def result(self):
        normal, stress = self.normal.metrics(), self.stress.metrics()
        return dict(grade=classify(normal, stress), normal=normal, stress=stress,
                    pause=round(self.pause, 3), chart=self.chart)
