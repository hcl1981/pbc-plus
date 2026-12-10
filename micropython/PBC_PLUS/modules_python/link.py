"""link -- two PicoBoy Color Plus over a USB-C cable.

    import link
    link.start()                 # the USB port now carries the link
    while not link.connected():  # wait for the other PicoBoy
        pass
    link.send((x, y))            # what the partner shall see
    pos = link.get()             # what the partner sent last (None: nothing yet)

Each side holds ONE value; the two are swapped in the background about
30 times a second. send() replaces the value, get() returns the
partner's latest one -- good for positions, scores, states. A value
may be a number, a text, True/False/None or a list/tuple of those
(a tuple arrives as a list), up to 56 bytes as JSON text.

link.first() is True on exactly one of the two devices (who serves,
who is player 1). While the link runs there is no USB: start link
programs from the menu on the device. link.stop() gives the port back.

Cable: USB-C to USB-C with D+, D- and GND connected, VBUS not.
"""
import json
import pbc_link as _l

MAX = _l.MAX

_count = -1
_value = None

start = _l.start
active = _l.active
connected = _l.connected
first = _l.first
stats = _l.stats


def stop():
    global _count, _value
    _l.stop()
    _count = -1
    _value = None


def send(value):
    """Offer `value` to the partner from now on."""
    _l.put(json.dumps(value, separators=(",", ":")))


def get():
    """The partner's latest value, None if there is none (yet)."""
    global _count, _value
    count, data = _l.take()
    if count != _count:
        _count = count
        try:
            _value = None if data is None else json.loads(data)
        except ValueError:
            _value = None
    return _value
