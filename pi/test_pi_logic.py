#!/usr/bin/env python3
"""Decides what to do: reacts to buttons and node answers, sends the requests.
Saving data is done by pi_serial_handler.py.

The brain is always in one of four states:
  start screen     - idle, the inout node shows START_SCREEN.
                     OK starts a plant cycle, the other button starts series registration.
  showing a result - _result: a done/error/abort message stays on the display until
                     OK is pressed, which goes to the start screen (it does not start a cycle)
  waiting for node - _busy, OK is ignored until the result arrives (this includes
                     the user choosing a series on the inout node)
  waiting for OK   - _pending is set, OK runs the next step. A warning (STATUS_WARNING,
                     e.g. a failed QR save) works the same way: OK retries.
                     If the prompt has a 'skip', the other button runs it instead
                     (watering and image can be skipped).

Every way out of a cycle (done, error, abort) goes through finish(), which shows the
message and waits for OK.
"""

import functools
import time
import traceback
import pi_serial_handler as handler

_pending = None  # {'ctx': ctx, 'resume': callable} — set while waiting for confirmation
_busy = False    # True while waiting for a node to deliver its result
_cycle = 0       # raised on every start/abort so late results can be ignored
_retry = None    # (due time, cycle, action) — a busy node to ask again
_result = False  # True while a done/error/abort message waits for OK

# series ID will be set dynamically based on the QR code of the plant.
SERIE_ID = None

# station node MAC set based on the QR code of the plant.
STATION_MAC = None

# camera node MAC set based on the QR code of the plant.
CAMERA_MAC = None

# inout node MAC set based on the QR code of the plant.
INOUT_MAC = None

ROLE_MACS = {}

# button body first byte
BUTTON_OTHER = 3
BUTTON_START = 2
BUTTON_ABORT = 1

# values must match the enums in espnow_protocol.h
STATUS_ERROR   = 1
STATUS_RUNNING = 2
STATUS_READY   = 3
STATUS_WARNING = 4   # NEW, must be added to espnow_protocol.h and the inout node.
                     # Not fatal: OK retries. The code is an ErrorCode.
                     # (STATUS_ERROR: the cycle is over, OK goes to the start screen)

# READY CODES
START_PROCESS  = 1   # "Place the plant on the scale and press OK when ready"
START_WATERING = 2   # "Put the pump-handle inside the soil and press OK when ready"
START_IMAGE    = 3   # "Remove the pump-handle and press OK when ready to take image"
NEXT_PLANT     = 4   # "QR saved. Show the next plant and press OK"
SERIES_DONE    = 5   # "All plants in the series are registered"
CYCLE_DONE     = 7   # "Done. Press OK to start the next plant"
ENOUGH_WATER   = 8   # "Plant needs no water. Press OK for the next plant"
START_SCREEN   = 9   # NEW, must be added to espnow_protocol.h and the inout node:
                     # "Press OK to start a plant, the other button to register a series"

# ErrorCode
NODE_BUSY          = 4
ABORTED_PROCESS    = 5
PLANT_NOT_FOUND    = 11
NODE_NOT_CONNECTED = 12
NODE_TIMEOUT       = 13
SYSTEM_ERROR       = 14
NO_SERIES          = 15
QR_NOT_SAVED       = 16  # NEW (replaces the RETRY_QR ReadyCode): "QR not saved. Check the
                         # plant and press OK to retry". Shown with STATUS_WARNING.
                         # Pick a number that is free in espnow_protocol.h.

# step -> RunningCode
RUNNING_CODES = {'qr': 2, 'scale': 2, 'water': 1, 'image': 3, 'register': 4}

# the node reads a single byte of water amount
MAX_WATER = 255

# seconds a node gets to deliver its result after its "ok"
TIMEOUTS = {
    'qr': 60,
    'scale': 80,
    'water': 240,
    'image': 240,
    'register': 60,
    'choose': 120,     # the user picks a series on the inout node
}

RETRY_DELAY = 3    # seconds before asking a busy node again
MAX_RETRIES = 5    # give up on a busy node after this many retries

MAX_SERIES_CHOICES = 10   # how many of the latest series the user can choose from

def load_node_macs():
    nodes = handler.api('GET', '/nodes')
    if nodes is None:
        print("Could not load node MACs, keeping the old ones")
        return
    ROLE_MACS.clear()
    for node in nodes:
        role = (node.get('roles') or '').lower()
        mac = (node.get('mac') or '').upper()
        if role and mac:
            ROLE_MACS[role] = mac
    print(f"Node MACs loaded: {ROLE_MACS}")

def node_for(role):
    mac = ROLE_MACS.get(role)
    for node_id, node_mac in handler.nodes.items():
        if node_mac == mac:
            return node_id
    return None

def show(status, code):
    """Update the inout node display."""
    inout = node_for('inout')
    if inout is not None:
        handler.send_request(inout, 'display', (status, code))

def go_home():
    """Show the start screen. Does nothing while a step is running or waiting for OK."""
    global _result
    _result = False
    if _busy or _pending is not None:
        return
    show(STATUS_READY, START_SCREEN)

def abort_station():
    station = node_for('station')
    if station is not None:
        handler.send_request(station, 'abort')

def _safe(callback):
    """Log errors from a callback and go back to the start screen instead of stopping the script."""
    @functools.wraps(callback)
    def wrapper(*args):
        global _cycle
        try:
            callback(*args)
        except Exception:
            traceback.print_exc()
            _cycle += 1
            try:
                abort_station()
                finish(f"error in {callback.__name__}", STATUS_ERROR, SYSTEM_ERROR)
            except Exception:
                traceback.print_exc()
    return wrapper

def request(ctx, role, step, command, params=(0, 0)):
    global _busy
    node_id = node_for(role)
    if node_id is None:
        finish(f"{role} node is not connected", STATUS_ERROR, NODE_NOT_CONNECTED)
        return

    ctx['step'] = step
    ctx['role'] = role
    ctx['command'] = command
    ctx['params'] = params
    _busy = True
    show(STATUS_RUNNING, RUNNING_CODES[step])
    handler.send_request(node_id, command, params, ctx=ctx, timeout=TIMEOUTS[step])

def confirm(ctx, code, resume, status=STATUS_READY, skip=None):
    """Show a message on the inout node display and wait for a button.
    OK runs resume. If skip is given, BUTTON_OTHER runs it instead (skips this measurement)."""
    global _pending, _busy
    if node_for('inout') is None:
        finish("inout node is not connected")
        return

    _busy = False
    _pending = {'ctx': ctx, 'resume': resume, 'skip': skip}
    show(status, code)

def warn(ctx, error_code, resume):
    """Something went wrong but the cycle can go on: show a warning, OK runs resume (retry).
    Use finish(..., STATUS_ERROR, ...) instead when the cycle should end."""
    confirm(ctx, error_code, resume, STATUS_WARNING)

### Database calls for qr code - series reading
def get_latest_series():
    return handler.api('GET', '/series/latest')

def get_series_plants(serie_id):
    return handler.api('GET', f'/series/{serie_id}/plants')

def save_qr_code(plant_id, qr_code):
    return handler.api('PATCH', f'/plants/{plant_id}', {'qr_code': qr_code})  # None = failed

# def start_reading_series():
#     """Show series id and plant count, then wait for OK."""
#     global _pending, _cycle
#     load_node_macs()
#     inout = node_for('inout')
#     if inout is None:
#         finish("inout node is not connected")
#         return

#     series = get_latest_series()
#     if not series:
#         finish("No series found", STATUS_ERROR, NO_SERIES)
#         return

#     plants = get_series_plants(series['id'])
#     if not plants:
#         finish("No plants in series found", STATUS_ERROR, NO_SERIES)
#         return

#     # each value is sent to the node as one byte
#     if series['id'] > 255 or len(plants) > 255:
#         finish("series id or plant count does not fit in one byte [NEED TO FIX THIS]",
#                STATUS_ERROR, SYSTEM_ERROR)
#         return

#     _cycle += 1
#     ctx = {'cycle': _cycle, 'plants': sorted(plants, key=lambda p: p['id']), 'index': 0, 'seen': set()}
#     _pending = {'ctx': ctx, 'resume': lambda: read_plant_qr(ctx)}
#     handler.send_request(inout, 'series_info', (series['id'], len(plants)))

def start_reading_series():
    """Send the latest series to the inout node and wait while the user chooses one.
    The list goes out one request at a time, each when the node has acked the one before
    (send_series_list). The node answers choose_series with the chosen series id,
    on_done ('choose') then continues in series_chosen()."""
    global _cycle, _busy
    inout = node_for('inout')
    if inout is None:
        finish("inout node is not connected")
        return

    series = handler.api('GET', '/series/latest')
    if isinstance(series, dict):    # a single series instead of a list
        series = [series]
    if not series:
        finish("No series found", STATUS_ERROR, NO_SERIES)
        return

    series_ids = [s['id'] for s in series[:MAX_SERIES_CHOICES]]
    # each value is sent to the node as one byte
    if max(series_ids) > 255:
        finish("series id does not fit in one byte [NEED TO FIX THIS]", STATUS_ERROR, SYSTEM_ERROR)
        return

    _cycle += 1
    ctx = {'cycle': _cycle, 'step': 'series_list', 'series_ids': series_ids, 'list_sent': 0}

    _busy = True
    send_series_list(ctx)

def send_series_list(ctx):
    """Send the next request of the series list. on_done calls this again when the node
    has acked the previous one, so requests never go out back to back (they got lost
    when they did). The last one is choose_series, which the node answers when the user
    has chosen. These are sent without show(): the node is already showing the list,
    a "running" screen would cover it."""
    inout = node_for('inout')
    if inout is None:
        finish("inout node is not connected")
        return

    series_ids = ctx['series_ids']
    n = ctx['list_sent']
    ctx['list_sent'] = n + 1

    if n == 0:
        handler.send_request(inout, 'get_series_start', (len(series_ids), 0), ctx=ctx, ack_only=True)
    elif n <= len(series_ids):
        handler.send_request(inout, 'get_series', (n - 1, series_ids[n - 1]), ctx=ctx, ack_only=True)
    else:
        ctx['step'] = 'choose'
        handler.send_request(inout, 'choose_series', (0, 0), ctx=ctx, timeout=TIMEOUTS['choose'])

def series_chosen(ctx, serie_id):
    """The user chose a series on the inout node: load its plants, then wait for OK to scan the first."""
    global _pending, _busy
    inout = node_for('inout')
    if inout is None:
        finish("inout node is not connected")
        return

    if serie_id not in ctx['series_ids']:
        finish(f"series {serie_id!r} was not one of the choices", STATUS_ERROR, SYSTEM_ERROR)
        return

    plants = get_series_plants(serie_id)
    if not plants:
        finish(f"No plants in series {serie_id} found", STATUS_ERROR, NO_SERIES)
        return

    if len(plants) > 255:
        finish("plant count does not fit in one byte [NEED TO FIX THIS]", STATUS_ERROR, SYSTEM_ERROR)
        return

    ctx['serie_id'] = serie_id
    ctx['plants'] = sorted(plants, key=lambda p: p['id'])
    ctx['index'] = 0
    ctx['seen'] = set()

    _busy = False
    _pending = {'ctx': ctx, 'resume': lambda: read_plant_qr(ctx), 'skip': None}
    handler.send_request(inout, 'series_info', (serie_id, len(plants)))

def read_plant_qr(ctx):
    print(f"Reading QR for plant {ctx['index'] + 1} of {len(ctx['plants'])}")
    request(ctx, 'station', 'register', 'read_qr_code')

def register_qr(ctx, qr_code):
    """Save the scanned code on the current plant, then ask for the next one."""
    retry = lambda: read_plant_qr(ctx)

    if qr_code in ctx['seen']:
        print(f"QR {qr_code!r} was already used in this series")
        warn(ctx, QR_NOT_SAVED, retry)
        return

    plant = ctx['plants'][ctx['index']]
    if save_qr_code(plant['id'], qr_code) is None:
        print(f"Could not save QR {qr_code!r} for plant {plant['id']}")
        warn(ctx, QR_NOT_SAVED, retry)
        return

    ctx['seen'].add(qr_code)
    ctx['index'] += 1
    if ctx['index'] < len(ctx['plants']):
        confirm(ctx, NEXT_PLANT, retry)
    else:
        finish("series registered", STATUS_READY, SERIES_DONE)

def start_cycle():
    global _pending, _cycle
    _cycle += 1
    _pending = None
    # request({'cycle': _cycle}, 'station', 'qr', 'read_qr_code')
    on_done({'cycle': _cycle, 'step': 'start'}, None, None)

def ask_image(ctx):
    """Ask for the image. BUTTON_OTHER skips it and ends the cycle."""
    confirm(ctx, START_IMAGE,
            lambda: request(ctx, 'camera', 'image', 'send_image'),
            skip=lambda: finish("image skipped", STATUS_READY, CYCLE_DONE))

def finish(reason, status=None, code=None):
    """Go back to idle. If a message is given, show it and keep it up until OK is
    pressed (then the start screen shows). Without a message the start screen is
    shown right away."""
    global _pending, _busy, _retry, _result
    _pending = None
    _busy = False
    _retry = None
    print(f"Cycle finished: {reason}")
    if status is not None:
        show(status, code)
        _result = True
    else:
        go_home()

@_safe
def on_node(node_id, mac, connected):
    # (re)show the start screen when a node comes online, e.g. after a power cycle
    if connected and not _result:
        go_home()

@_safe
def on_tick():
    """Called from the handler's main loop; sends a retry when it is due."""
    global _retry
    if _retry is None or time.monotonic() < _retry[0]:
        return
    _, cycle, action = _retry
    _retry = None
    if cycle == _cycle:
        action()

@_safe
def on_button(node_id, body):
    global _pending, _cycle
    if not body:
        return

    if body[0] == BUTTON_START:
        if _busy:
            print("OK ignored, still waiting for a node")
        elif _pending is not None:
            resume = _pending['resume']
            _pending = None
            resume()
        elif _result:
            # a result/error was showing: OK acknowledges it and shows the start screen
            go_home()
        else:
            # on the start screen: start a plant cycle
            # load_node_macs()
            start_cycle()

    elif body[0] == BUTTON_ABORT:
        was_idle = not _busy and _pending is None
        _cycle += 1      # anything still on its way now belongs to an old cycle
        abort_station()
        # idle = start screen or a result is showing: leave the display as it is
        if not was_idle:
            finish("aborted", STATUS_ERROR, ABORTED_PROCESS)

    elif body[0] == BUTTON_OTHER:
        if _pending is not None:
            # waiting for OK: the other button skips this step, where that is possible
            skip = _pending.get('skip')
            if skip is None:
                print("This step cannot be skipped")
            else:
                _pending = None
                skip()
        elif not _busy and not _result:
            start_reading_series()
    else:
        print(f"Unknown button {body[0]}")

def error_code(error):
    """Translate an error from the handler to an ErrorCode for the display."""
    code = str(error).partition(':')[2]
    if code.isdigit():
        return int(code)
    if error == 'timeout':
        return NODE_TIMEOUT
    if error in ('error:no_node', 'error:hub_send_failed'):
        return NODE_NOT_CONNECTED
    return SYSTEM_ERROR

@_safe
def on_done(ctx, result, error):
    global _retry
    if not ctx or ctx.get('cycle') != _cycle:
        print(f"Ignored result from an old cycle: {result!r} {error!r}")
        return
    step = ctx['step']

    # try again later if the node is busy (we stay _busy meanwhile)
    if error == f'error:{NODE_BUSY}' and step in ('water', 'image', 'register'):
        ctx['retries'] = ctx.get('retries', 0) + 1
        if ctx['retries'] <= MAX_RETRIES:
            _retry = (time.monotonic() + RETRY_DELAY, _cycle,
                      lambda: request(ctx, ctx['role'], step, ctx['command'], ctx['params']))
            return

    ctx['retries'] = 0

    if error:
        # never leave the pump running if we lost track of it
        if step == 'water':
            abort_station()
        if step == 'register':
            # keep the progress: OK scans the same plant again
            print(f"register failed: {error}, press OK to retry")
            warn(ctx, error_code(error), lambda: read_plant_qr(ctx))
            return
        finish(f"{step} failed: {error}", STATUS_ERROR, error_code(error))
        return

    if step == 'series_list':
        send_series_list(ctx)     # the node acked, send the next one

    elif step == 'choose':
        series_chosen(ctx, result)

    elif step == 'register':
        register_qr(ctx, result)

    elif step == 'start':
        confirm(ctx, START_PROCESS, lambda: request(ctx, 'station', 'qr', 'read_qr_code'))

    elif step == 'qr':
        plant = handler.api('GET', f'/plants/qr/{result}')
        if plant is None:
            finish(f"no plant with qr code {result!r}", STATUS_ERROR, PLANT_NOT_FOUND)
            return
        ctx['plant'] = plant
        request(ctx, 'station', 'scale', 'read_scale')

    elif step == 'scale':
        water = round(ctx['plant']['target_weight'] - result)
        if water <= 0:
            finish("plant already at target weight", STATUS_READY, ENOUGH_WATER)
            return
        ctx['water_amount'] = min(water, MAX_WATER)
        confirm(ctx, START_WATERING,
                lambda: request(ctx, 'station', 'water', 'water_process', (ctx['water_amount'], 0)),
                skip=lambda: ask_image(ctx))   # BUTTON_OTHER: skip the watering

    elif step == 'water':
        ask_image(ctx)

    elif step == 'image':
        finish("done", STATUS_READY, CYCLE_DONE)

if __name__ == '__main__':
    load_node_macs()
    handler.on_button = on_button
    handler.on_done = on_done
    handler.on_node = on_node
    handler.on_tick = on_tick
    handler.run()