#!/usr/bin/env python3
"""Validate one complete native-profile CSV and summarize timed, observed intervals.

No third-party packages, donor archives, GPU access or file writes.  A capture's
origin (retail console versus Xemu) must be attested separately, not inferred.
"""
import argparse, csv, json, re, sys
from fractions import Fraction
from pathlib import Path
U32 = (1 << 32) - 1
U64 = (1 << 64) - 1
PAGE_MIB = 256
FIELDS = 'frame mode result loop_start frame_start frame_end logic_ticks hal_build_ticks gather_ticks decode_ticks submit_ticks begin_ticks draw_ticks end_ticks flip_ticks gpu_wait_ticks vblank_wait_ticks arena_wait_ticks lists submits rows runs refused_calls refused_rows refused_triangles input_tris emitted_tris clipped_away packets texture_binds gpu_waits vblank_waits arena_stalls texture_creates texture_updates texture_frees texture_failures texture_fresh_skips arena_used_hi arena_capacity issued0 issued1 retired0 retired1 ram_total ram_free ram_min ram_ok clock_invalid'.split()
BIG = set(FIELDS[3:18])
TIMES = FIELDS[6:18]
META = 'qpc_hz level craft frames texture_events texture_event_capacity texture_detail_overflow frame_skipped ram_failures min_available_pages profile_requested_bytes clock_invalid_frames'.split()
OPTIONAL_META = {'raster_width', 'raster_height', 'raster_pitch', 'crt_counter_supported'}
TFIELDS = 'local_frame_row tag material width height requested_bytes allocated_bytes'.split()
DEC = re.compile('(?:0|[1-9][0-9]{0,19})\\Z')
NAMES = [
    'Mos Eisley',
    'Barkhesh',
    'Nonnah',
    'Corellia',
    'Gerrard V',
    'Jade Moon',
    'Construction Yards',
    'Kile II',
    'Kessel I',
    'Kessel II',
    'Taloraan',
    'Fest',
    'Chandrila',
    'Sullust',
    'Moff Seerdon',
    'Calamari',
    'Beggar’s Canyon',
    'Death Star trench',
    'Battle of Hoth',
]

class Invalid(ValueError):
    pass

def need(ok, s):
    if not ok:
        raise Invalid(s)

def num(v, m=U32):
    need(DEC.fullmatch(v) and int(v) <= m, 'invalid unsigned decimal: ' + v[:70])
    return int(v)

def pairs(parts, big=()):
    need(len(parts) % 2 == 0, 'uneven metadata')
    names = parts[::2]
    need(len(set(names)) == len(names), 'duplicate metadata key')
    return {k: num(v, U64 if k in big else U32) for k, v in zip(names, parts[1::2])}

def quant(a):
    if not a:
        return None
    s = sorted(a)
    n = len(s)
    return {label: round(float(s[(q * n + 99) // 100 - 1]), 3) for label, q in [('p50', 50), ('p95', 95), ('p99', 99), ('max', 100)]}

def hangar(w):
    need(len(w) == 80 and w[1:3] == [1, 80], 'hangar snapshot word count/version')
    magic = w[0]
    if magic in (1213091662, 1212306771):
        need(not any(w[3:]), 'hangar sentinel carries invented measurements')
        return {'status': 'no session' if magic == 1213091662 else 'writer busy; no coherent snapshot'}
    need(magic == 1213350193, 'unsupported hangar snapshot')
    run, level, phase, pkg, frames, n, bad, total, last, mn, mi, mp, mask, car, filt, p8, ended, result, stamp, tag, packed = w[3:24]
    need(run > 0 and level <= 19 and (phase <= 4) and (mask < 256) and (car in (0, 1)) and (p8 in (0, 1)) and (ended in (0, 1)), 'hangar header values')
    need((phase == 4) == bool(ended) and (ended or result == U32), 'hangar lifecycle')
    if n:
        need(0 < total < U32 and mn <= last <= total and all((x == U32 or mn <= x <= total for x in (mi, mp))) and (min(mi, mp) == mn), 'hangar RAM range')
    else:
        need(mn == mi == mp == U32, 'unmeasured hangar minimum')
    slots = []
    m = ns = 0
    for i in range(8):
        k, low, recent, kind, label, laststamp, entry = w[24 + i * 7:31 + i * 7]
        if not k:
            need([low, recent, kind, label, laststamp, entry] == [U32] * 6, 'unseen hangar slot with data')
            continue
        need(n and mn <= low <= recent <= total and (1 <= entry <= 8) and (kind == label), 'hung/invalid settled hangar slot')
        m |= 1 << i
        ns += k
        slots.append({'slot': i, 'entry': entry, 'kind': kind, 'label': label, 'samples': k, 'last_free_pages': recent, 'min_free_pages': low, 'last_retire_stamp': None if laststamp == U32 else laststamp})
    need(m == mask and ns <= min(n, frames), 'hangar settled mask/sample count')
    return {
        'status': 'coherent',
        'session': run,
        'level_raw': level,
        'phase': phase,
        'ended': bool(ended),
        'original_result': None if result == U32 else result,
        'p8_build': bool(p8),
        'car_cheat': bool(car),
        'texture_filter': filt,
        'packages_returned': pkg,
        'rendered_frames': frames,
        'kernel_samples': n,
        'kernel_failures': bad,
        'total_pages': total if n else None,
        'min_free_pages': mn if n else None,
        'min_free_MiB': mn / PAGE_MIB if n else None,
        'initialization_min_pages': None if mi == U32 else mi,
        'render_min_pages': None if mp == U32 else mp,
        'last_free_pages': last if n else None,
        'settled_slots': slots,
        'last_retire_stamp': None if stamp == U32 else stamp,
    }

def load(path, allow_legacy=False):
    need(path.stat().st_size <= 12 * 1024 * 1024, 'file exceeds a complete supported title capture')
    txt = path.read_text(encoding='ascii')
    lines = list(csv.reader(txt.splitlines(), strict=True))
    need(lines and lines[0] and (lines[0][0] == '# rs3d_hw_profile_v1'), 'missing/unsupported capture version')
    need(lines[-1] and lines[-1][0] == '# complete', 'truncated capture: no final completion trailer')
    h = pairs(lines[0][1:], {'qpc_hz'})
    legacy = 'clock_invalid_frames' not in h
    need(not legacy or allow_legacy, 'legacy profile without inner-clock validity (use --allow-legacy only for unqualified inspection)')
    need(set(META) - ({'clock_invalid_frames'} if legacy else set()) <= set(h) and (not set(h) - set(META) - OPTIONAL_META), 'missing/unsupported metadata keys')
    need(h.get('clock_invalid_frames', 0) == 0, 'backwards hardware clock recorded by producer')
    h['_legacy_clock'] = legacy
    need(0 < h['qpc_hz'] < U64 and h['level'] <= 19 and (1 <= h['frames'] <= 1800) and (h['texture_events'] <= h['texture_event_capacity'] <= 2048), 'invalid metadata limits')
    raster_keys = OPTIONAL_META & set(h)
    need(raster_keys == OPTIONAL_META or (not raster_keys and allow_legacy), 'missing/partial raster and CRT counter capability metadata')
    if 'raster_width' in h:
        need((h['raster_width'], h['raster_height']) in ((640, 480), (1280, 720)), 'unsupported raster')
    if 'raster_pitch' in h:
        need('raster_width' in h and 4 * h['raster_width'] <= h['raster_pitch'] < U32 and (h['raster_pitch'] % 4 == 0), 'unsupported raster pitch')
    if 'crt_counter_supported' in h:
        need(h['crt_counter_supported'] in (0, 1) and (not h['crt_counter_supported'] or (h['raster_width'], h['raster_height']) == (1280, 720)), 'invalid CRT-support flag')
    need(not h['frame_skipped'], 'skipped hardware rows: cannot certify consecutive endpoints')
    tr = pairs(lines[-1][1:])
    need(tr == {'frames': h['frames'], 'texture_events': h['texture_events']}, 'completion trailer disagrees with header')
    phase = 0
    rows = []
    ev = []
    hg = None
    for r in lines[1:-1]:
        need(r and r[0], 'empty capture row')
        k = r[0]
        if k == '# hangar_snapshot':
            need(hg is None, 'duplicate hangar snapshot')
            hg = hangar([num(x) for x in r[1:]])
            continue
        if k.startswith('# '):
            if k == '# texture_detail':
                need(phase == 1 and r[1:] == TFIELDS, 'invalid texture section header')
                phase = 2
                continue
            need(phase == 0 and (k.startswith('# GPU/arena/vblank waits') or k.startswith('# GPU wait') or k.startswith('# Wait') or k.startswith('# CPU wait')), 'unknown or misplaced capture comment')
            continue
        if phase == 0:
            frame_fields = FIELDS[:-1] if legacy else FIELDS
            need(r == frame_fields, 'unsupported frame counter schema or ordering')
            phase = 1
            continue
        if phase == 1:
            need(len(r) == len(frame_fields), 'frame field count')
            need(len(rows) < h['frames'], 'excess frame rows')
            rows.append({k: num(v, U64 if k in BIG else U32) for k, v in zip(frame_fields, r)})
            continue
        need(k == 'T' and len(r) == 8 and (len(ev) < h['texture_events']), 'invalid texture record')
        vals = [num(x) for x in r[1:]]
        need(vals[2] == U32 or vals[2] < 2048, 'unknown scoped ModernTex resolver slot')
        need(vals[0] < h['frames'] and (not ev or ev[-1][0] <= vals[0]), 'texture record outside or out of row order')
        tag = vals[1]
        op = tag & 255
        site = tag >> 16
        ok = bool(tag & 512)
        need(op in (1, 2, 3) and site in (1, 2, 3, 4) and (not tag & 63488) and (ok == (site == 1)) and (not tag & 1024 or (ok and op == 2)), 'unsupported texture event flags')
        ev.append(vals)
    need(phase == 2 and len(rows) == h['frames'] and (len(ev) == h['texture_events']), 'incomplete capture sections')
    need(hg is not None or allow_legacy, 'missing final hangar snapshot')
    return (h, rows, ev, hg)

def summarize(h, rows, events, hg):
    f = h['qpc_hz']
    prev = None
    ram_min = U32
    ram_total = None
    errors = 0
    interval = []
    ret = []
    last_hi = 0
    for i, r in enumerate(rows):
        label = 'row ' + str(i) + ': '
        check = lambda ok, msg: need(ok, label + msg)
        check(not r.get('clock_invalid', 0), 'backwards hardware clock in row')
        check(0 < r['loop_start'] <= r['frame_start'] <= r['frame_end'] < U64, 'invalid absolute clock')
        span = r['frame_end'] - r['frame_start']
        check(r['result'] in (0, 1) and r['ram_ok'] in (0, 1), 'unsupported result/status')
        check(r['logic_ticks'] == r['frame_start'] - r['loop_start'], 'loop/logic clock disagreement')
        check(r['decode_ticks'] <= r['gather_ticks'] <= span and r['hal_build_ticks'] <= span and (r['flip_ticks'] <= span), 'CPU phase outside frame')
        check(r['begin_ticks'] + r['draw_ticks'] + r['end_ticks'] == r['submit_ticks'] <= span, 'submit phase clock mismatch')
        check(all((r[k] < U64 and r[k] <= span for k in ('gpu_wait_ticks', 'vblank_wait_ticks', 'arena_wait_ticks'))), 'invalid/saturated wait timer')
        check(all((r[k] != U32 for k in ('refused_calls', 'refused_rows', 'refused_triangles', 'issued0', 'issued1', 'retired0', 'retired1'))), 'unsupported/saturated loss or presentation counters')
        check(r['lists'] == r['submits'] and (r['result'] or not (r['lists'] or r['submits'])), 'unpaired ordered list submission')
        check(r['rows'] == 3 * r['input_tris'] and r['refused_rows'] == 3 * r['refused_triangles'] and (r['refused_calls'] <= r['refused_triangles'] <= 10*r['refused_calls']), 'row/triangle accounting')
        check(r['clipped_away'] <= r['input_tris'] and r['emitted_tris'] >= r['input_tris'] - r['clipped_away'] and (r['packets'] <= r['emitted_tris']) and (r['texture_binds'] <= r['runs']), 'draw/packet accounting')
        check(r['texture_fresh_skips'] <= r['texture_updates'], 'fresh texture count exceeds successful updates')
        for n in (0, 1):
            check(0 <= r['issued' + str(n)] - r['retired' + str(n)] <= 1, 'invalid outstanding native-HD generation count')
        check(r['issued0'] <= r['issued1'] and r['retired0'] <= r['retired1'], 'presentation counters regressed')
        check(0 < r['arena_capacity'] < U32 and last_hi <= r['arena_used_hi'] < U32, 'unsupported arena capacity/high-water')
        last_hi = r['arena_used_hi']
        if r['ram_ok']:
            check(0 < r['ram_total'] < U32 and 0 <= r['ram_free'] <= r['ram_total'], 'invalid kernel pages')
            check(ram_total is None or ram_total == r['ram_total'], 'total physical RAM changed')
            ram_total = r['ram_total']
            ram_min = min(ram_min, r['ram_free'])
        else:
            errors += 1
            check(r['ram_free'] == U32, 'unknown RAM disguised as a measurement')
        check(r['ram_min'] == ram_min, 'incorrect running RAM minimum')
        if prev:
            check(r['frame'] == prev['frame'] + 1 & U32, 'nonconsecutive frame numbers')
            check(prev['frame_end'] <= r['loop_start'] and prev['frame_end'] < r['frame_end'], 'nonmonotonic/overlapping frame endpoints')
            check(prev['retired1'] <= r['retired0'] and prev['issued1'] <= r['issued0'], 'presentation history restarted')
            interval.append(r['frame_end'] - prev['frame_end'])
            ret.append(r['retired1'] - prev['retired1'])
        prev = r
    need(errors == h['ram_failures'] and ram_min == h['min_available_pages'], 'kernel RAM summary disagrees with rows')
    n = len(interval)
    dt = sum(interval)
    p0 = rows[0]
    p1 = rows[-1]
    positive = sum(ret)
    observed = h.get('crt_counter_supported', int(any((r['issued1'] or r['retired1'] for r in rows))))
    if not observed:
        need(not any((r['issued1'] or r['retired1'] for r in rows)), 'presentation data despite unsupported capability flag')
    tt = lambda k: sum((r[k] for r in rows))
    ms = lambda q: round(1000 * q / f, 3)
    percent = quant([Fraction(x * 1000, f) for x in interval])
    per = {k: quant([Fraction(r[k] * 1000, f) for r in rows]) for k in TIMES}
    worst = {}
    for window in (30, 60):
        if n >= window:
            choices = [(sum(interval[i:i + window]), sum(ret[i:i + window])) for i in range(n - window + 1)]
            worst[str(window)] = {
                'simulation_fps': round(min((window * f / t for t, _ in choices)), 3),
                'positive_retirements_per_s': round(min((j * f / t for t, j in choices)), 3) if observed else None,
            }
    samples = [{'to_frame': rows[i + 1]['frame'], 'interval_ticks': v, 'interval_ms': ms(v), 'new_confirmed_retirements': ret[i] if observed else None, 'late_over_33_333ms': v * 30 > f} for i, v in enumerate(interval)]
    level = h['level']
    totals = {k: tt(k) for k in FIELDS[18:39] if k != 'arena_used_hi'}
    return {
        'file_complete': True,
        'mission_number': level + 1 if level < 19 else None,
        'level_raw': level,
        'mission': NAMES[level] if level < 19 else 'developer/test level',
        'craft_raw': h['craft'],
        'qpc_hz': f,
        'raster': [h['raster_width'], h['raster_height']] if 'raster_width' in h else None,
        'raster_pitch': h.get('raster_pitch'),
        'crt_counter_supported': bool(h['crt_counter_supported']) if 'crt_counter_supported' in h else None,
        'inner_clock_validity_supported': not h['_legacy_clock'],
        'hardware_provenance': 'Not encoded: distinguish console, Xemu, and synthetic fixture externally.',
        'rows': len(rows),
        'frame_first': p0['frame'],
        'frame_last': p1['frame'],
        'modes': sorted({r['mode'] for r in rows}),
        'backend_not_ready_rows': sum((not r['result'] for r in rows)),
        'measured_endpoints': {
            'first_end': p0['frame_end'],
            'last_end': p1['frame_end'],
            'elapsed_ticks': dt,
            'elapsed_ms': ms(dt),
            'updates': n,
            'simulation_fps': round(n * f / dt, 3) if n else None,
            'positive_retirements': positive if observed else None,
            'distinct_confirmed_per_s': round(positive * f / dt, 3) if n and observed else None,
            'pending_first': p0['issued1'] - p0['retired1'] if observed else None,
            'pending_last': p1['issued1'] - p1['retired1'] if observed else None,
            'late_over_33_333ms': sum((x * 30 > f for x in interval)),
            'without_new_retirement': sum((x == 0 for x in ret)) if observed else None,
            'multiple_new_retirements': sum((x > 1 for x in ret)) if observed else None,
        },
        'interval_ms': percent,
        'intervals': samples,
        'phase_ms': per,
        'worst_contiguous_windows': worst,
        'queue_loss_free': not totals['refused_calls'],
        'timing_warning': None if not totals['refused_calls'] else 'Geometry was refused and failure reporting can perform I/O. These timings are not comparable to a clean, fully rendered workload.',
        'totals_all_rows': totals,
        'peak_gathered_rows': max((r['rows'] for r in rows)),
        'peak_draw_runs': max((r['runs'] for r in rows)),
        'emitted_tl_rows_all_rows': 3 * tt('emitted_tris'),
        'arena_lifetime_high_water_rows': last_hi,
        'arena_capacity_levels': sorted({r['arena_capacity'] for r in rows}),
        'ram': {
            'total_pages': ram_total,
            'minimum_free_pages': None if ram_min == U32 else ram_min,
            'minimum_free_MiB': None if ram_min == U32 else ram_min / PAGE_MIB,
            'last_free_pages': p1['ram_free'] if p1['ram_ok'] else None,
            'kernel_errors': errors,
            'profile_requested_bytes': h['profile_requested_bytes'],
        },
        'texture': {
            'recorded_details': len(events),
            'capacity': h['texture_event_capacity'],
            'overflow': h['texture_detail_overflow'],
            'aggregate_valid_despite_detail_overflow': True, 'material_field': 'Scoped ModernTex resolver slot, not unique asset ID; UINT32_MAX means unknown.',
        },
        'hangar': hg or {'status': 'snapshot not supplied'},
        'notes': [
            'Rates use identical first/last backend-end stamps, excluding the first counted row from intervals. Queued flips are not retirements.',
            'A zero-retirement interval means no new confirmed generation at these endpoints, not the number of physical vblanks which repeated an image.',
            'Phase/wait percentiles describe all rows including the first. Decode is within gather; begin/draw/end compose submit; GPU/arena/vblank waits overlap enclosing phases. Do not add these series.',
            'Nearest-rank percentiles. One capture does not establish sustained performance across the campaign.',
        ],
    }

def cli():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('csv', type=Path)
    p.add_argument('--json', action='store_true')
    p.add_argument('--allow-legacy', action='store_true', help='inspect older v1 captures without asserting unsupported inner-clock/raster properties')
    p.add_argument('--require-stock64', action='store_true')
    p.add_argument('--require-native720', action='store_true')
    p.add_argument('--require-positive-retirement', action='store_true')
    p.add_argument('--require-no-drops', action='store_true', help='reject degraded timing workloads but do not hide a valid capacity-loss diagnosis')
    a = p.parse_args()
    try:
        r = summarize(*load(a.csv, a.allow_legacy))
        ep = r['measured_endpoints']
        need(not a.require_stock64 or r['ram']['total_pages'] == 16384, 'stock-64-MiB RAM not established')
        need(not a.require_native720 or (r['raster'] == [1280, 720] and r['raster_pitch'] == 5120 and r['crt_counter_supported'] and r['inner_clock_validity_supported']), 'file does not establish native 1280x720 mode')
        need(not a.require_no_drops or r['queue_loss_free'], 'queue capacity loss: these timings are not comparable to a clean workload')
        need(not a.require_positive_retirement or (ep['positive_retirements'] or 0) > 0, 'no positive retirement interval established')
    except (OSError, UnicodeError, ValueError, csv.Error) as e:
        print('REFUSED:', e, file=sys.stderr)
        return 2
    if a.json:
        print(json.dumps(r, indent=2, ensure_ascii=False))
        return 0
    print(f"{r['mission']} (mission {r['mission_number']}, raw {r['level_raw']}), craft {r['craft_raw']}; {r['qpc_hz']} QPC ticks/s, {r['rows']} complete rows.")
    print(f"Frame ends {r['frame_first']}→{r['frame_last']}: {ep['updates']} updates, {ep['positive_retirements']} positive retirements over {ep['elapsed_ms']} ms; {ep['simulation_fps']} updates/s, {ep['distinct_confirmed_per_s']} confirmed presentations/s.")
    print('Interval ms (nearest rank):', r['interval_ms'], '; >33⅓ ms:', ep['late_over_33_333ms'], '; no new confirmed image:', ep['without_new_retirement'])
    print('Worst consecutive windows:', r['worst_contiguous_windows'])
    print('CPU phase and wait ms (nested, not additive):', r['phase_ms'])
    print('Counts over all rows:', r['totals_all_rows'])
    if r['timing_warning']:
        print('WARNING:',r['timing_warning'])
    print('Gathered/arena peaks, arena capacities:', r['peak_gathered_rows'], r['arena_lifetime_high_water_rows'], r['arena_capacity_levels'])
    print('Whole guest RAM:', r['ram'])
    print('Texture details:', r['texture'])
    print('Hangar:', r['hangar'])
    print(r['hardware_provenance'])
    if not r['inner_clock_validity_supported']:
        print('Legacy: inner-clock validity is unavailable, not certified.')
    return 0
if __name__ == '__main__':
    sys.exit(cli())
