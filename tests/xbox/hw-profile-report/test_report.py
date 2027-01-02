#!/usr/bin/env python3
"""Synthetic fixtures for the public, read-only file interpreter; no game data."""
import csv, importlib.util, tempfile, unittest
from pathlib import Path
TOOL = Path(__file__).resolve().parents[3] / 'tools/xbox/report-hw-profile.py'
spec = importlib.util.spec_from_file_location('report_hw', TOOL)
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

def coherent_hangar():
    n = [
        1213350193,
        1,
        80,
        7,
        18,
        4,
        10,
        14,
        20,
        0,
        16384,
        2000,
        400,
        800,
        400,
        1 << 2,
        1,
        0,
        1,
        1,
        3,
        m.U32,
        50463235,
        196611,
    ]
    for slot in range(8):
        n.extend([3, 400, 600, 3, 3, m.U32, 3] if slot == 2 else [0] + [m.U32] * 6)
    return ['# hangar_snapshot'] + n

def fixture(n=65, extra=True):
    meta = dict(qpc_hz=90000, level=18, craft=4, frames=n, texture_events=1, texture_event_capacity=1, texture_detail_overflow=9, frame_skipped=0, ram_failures=0, min_available_pages=1936, profile_requested_bytes=291216, clock_invalid_frames=0)
    if extra:
        meta.update(raster_width=1280, raster_height=720, raster_pitch=5120, crt_counter_supported=1)
    out = [['# rs3d_hw_profile_v1'] + [j for kv in meta.items() for j in kv], ['# GPU/arena/vblank waits are measured CPU intervals within frame phases; do not sum them into a frame budget. HAL flips before rendering the current list.'], m.FIELDS[:]]
    t = 100000
    issued = 300
    retired = 300
    for i in range(n):
        r = {k: 0 for k in m.FIELDS}
        r.update(frame=i + 45, mode=0, result=1, loop_start=t, frame_start=t + 10, frame_end=t + 1110, logic_ticks=10, hal_build_ticks=100, gather_ticks=160, decode_ticks=125, submit_ticks=360, begin_ticks=20, draw_ticks=290, end_ticks=50, flip_ticks=40, gpu_wait_ticks=120, arena_wait_ticks=24, vblank_wait_ticks=10, lists=1, submits=1, rows=30, runs=3, input_tris=10, emitted_tris=15, clipped_away=1, packets=4, texture_binds=2, gpu_waits=4, arena_stalls=1, vblank_waits=1, texture_creates=1 if i == 4 else 0, arena_used_hi=300 + i, arena_capacity=4095, ram_ok=1, ram_total=16384, ram_free=2000 - i, ram_min=2000 - i, issued0=issued, retired0=retired)
        issued += 1
        retired += 0 if i == 10 else 2 if i == 11 else 1
        r.update(issued1=issued, retired1=retired)
        out.append([r[k] for k in m.FIELDS])
        t += 3600 if i == 5 else 3000
    out[0][out[0].index('min_available_pages') + 1] = 2001 - n
    out.extend([['# texture_detail'] + m.TFIELDS, ['T', 4, 66305, 17, 32, 32, 4096, 4096], coherent_hangar(), ['# complete', 'frames', n, 'texture_events', 1]])
    return out

class Report(unittest.TestCase):

    def analyze(self, arr, legacy=False):
        with tempfile.TemporaryDirectory() as dr:
            p = Path(dr) / 'test.csv'
            with open(p, 'w', encoding='ascii', newline='') as f:
                csv.writer(f).writerows(arr)
            return m.summarize(*m.load(p, legacy))

    def setfield(self, a, k, i, v):
        a[3 + i][m.FIELDS.index(k)] = v

    def fail(self, a):
        self.assertRaises(m.Invalid, self.analyze, a)

    def test_complete(self):
        a = fixture()
        r = self.analyze(a)
        e = r['measured_endpoints']
        self.assertEqual([r['mission_number'], r['level_raw'], r['mission']], [19, 18, 'Battle of Hoth'])
        self.assertEqual([e['updates'], e['positive_retirements'], e['elapsed_ticks'], e['without_new_retirement'], e['multiple_new_retirements'], e['late_over_33_333ms']], [64, 64, 192600, 1, 1, 1])
        self.assertEqual(r['interval_ms'], {'p50': 33.333, 'p95': 33.333, 'p99': 40.0, 'max': 40.0})
        self.assertEqual(r['texture']['overflow'], 9)
        self.assertEqual(r['totals_all_rows']['input_tris'], 650)
        self.assertEqual(r['hangar']['settled_slots'][0]['min_free_pages'], 400)
        self.assertEqual(r['raster'], [1280, 720])
        self.assertEqual(self.analyze(fixture(extra=True))['raster'], [1280, 720])
        self.assertEqual(r['worst_contiguous_windows']['30']['simulation_fps'], round(30 * 90000 / 90600, 3))

    def test_truncate_and_extra(self):
        self.fail(fixture()[:-1])
        a = fixture()
        del a[3]
        self.fail(a)
        a = fixture()
        a.append(['# generated'])
        self.fail(a)
        a = fixture()
        a.insert(3, a[3])
        self.fail(a)

    def test_clocks(self):
        for k, v in [('loop_start', 0), ('frame_end', 3), ('logic_ticks', 5), ('gather_ticks', 40), ('submit_ticks', 100), ('end_ticks', m.U64), ('gpu_wait_ticks', m.U64), ('arena_wait_ticks', 9999)]:
            a = fixture()
            self.setfield(a, k, 1, v)
            self.fail(a)

    def test_counts_and_generation(self):
        for k, v in [('frame', 999), ('rows', 29), ('input_tris', m.U32), ('texture_fresh_skips', 10), ('refused_rows', 1), ('refused_calls', m.U32), ('emitted_tris', 2), ('arena_capacity', 0), ('retired0', 0), ('retired1', m.U32), ('ram_total', 123), ('ram_min', 9999), ('issued1', 9000), ('clock_invalid', 1)]:
            a = fixture()
            self.setfield(a, k, 1, v)
            self.fail(a)

    def test_headers(self):
        for k, v in [('qpc_hz', 0), ('level', 20), ('texture_events', 10), ('texture_event_capacity', 0), ('frame_skipped', 1), ('ram_failures', 1), ('min_available_pages', 32), ('clock_invalid_frames', 1)]:
            a = fixture()
            a[0][a[0].index(k) + 1] = v
            self.fail(a)
        a = fixture()
        a[0] += a[0][1:3]
        self.fail(a)
        a = fixture()
        a[2][2] = 'guess'
        self.fail(a)
        a = fixture()
        a[-1][-1] = 5
        self.fail(a)

    def test_optional_hangar(self):
        for magic in (1213091662, 1212306771):
            a = fixture()
            a[-2] = ['# hangar_snapshot', magic, 1, 80] + [0] * 77
            self.assertNotEqual(self.analyze(a)['hangar']['status'], 'coherent')
            a[-2][-1] = 1
            self.fail(a)
        a = fixture()
        a[-2][-1] = 0
        self.fail(a)
        a = fixture()
        del a[-2]
        self.fail(a)
        self.assertEqual(self.analyze(a, True)['hangar']['status'], 'snapshot not supplied')
        a = fixture()
        a[-2][1 + 15] = 7
        self.fail(a)

    def test_texture_detail(self):
        a = fixture()
        a[-3][1] = 1000
        self.fail(a)
        a = fixture()
        a[-3][2] = 65535
        self.fail(a)
        a = fixture()
        a[-3][2] = 196609
        a[-3][-2] = m.U32
        a[-3][-1] = 0
        self.assertEqual(self.analyze(a)['texture']['overflow'], 9)

    def test_ram_unavailable(self):
        a = fixture()
        self.setfield(a, 'ram_ok', 64, 0)
        self.setfield(a, 'ram_total', 64, 0)
        self.setfield(a, 'ram_free', 64, m.U32)
        self.setfield(a, 'ram_min', 64, 1937)
        a[0][a[0].index('ram_failures') + 1] = 1
        a[0][a[0].index('min_available_pages') + 1] = 1937
        r = self.analyze(a)
        self.assertEqual(r['ram']['kernel_errors'], 1)
        self.assertIsNone(r['ram']['last_free_pages'])

    def test_degraded_workload(self):
        a = fixture()
        self.setfield(a, 'refused_calls', 3, 2)
        self.setfield(a, 'refused_rows', 3, 9)
        self.setfield(a, 'refused_triangles', 3, 3)
        r = self.analyze(a)
        self.assertFalse(r['queue_loss_free'])
        self.assertIn('not comparable', r['timing_warning'])
        self.setfield(a, 'refused_calls', 3, 0)
        self.fail(a)

    def test_no_fake_retirements(self):
        a = fixture()
        for i in range(65):
            for k in ('issued0', 'issued1', 'retired0', 'retired1'):
                self.setfield(a, k, i, 0)
        a[0][a[0].index('crt_counter_supported') + 1] = 0
        self.assertIsNone(self.analyze(a)['measured_endpoints']['positive_retirements'])
        a[0][a[0].index('crt_counter_supported') + 1] = 1
        self.assertEqual(self.analyze(a)['measured_endpoints']['positive_retirements'], 0)

    def test_legacy_explicit_only(self):
        a = fixture(extra=False)
        start = a[0].index('clock_invalid_frames')
        del a[0][start:start + 2]
        a[2] = a[2][:-1]
        for i in range(65):
            a[3 + i] = a[3 + i][:-1]
        self.fail(a)
        r = self.analyze(a, True)
        self.assertFalse(r['inner_clock_validity_supported'])
        self.assertIsNone(r['raster'])

    def test_single_endpoint(self):
        a = fixture(5)
        a[-3][1] = 0
        del a[4:8]
        a[-1][2] = 1
        a[0][a[0].index('frames') + 1] = 1
        a[0][a[0].index('min_available_pages') + 1] = 2000
        r = self.analyze(a)
        self.assertIsNone(r['measured_endpoints']['simulation_fps'])
        self.assertIsNone(r['interval_ms'])
if __name__ == '__main__':
    unittest.main()
