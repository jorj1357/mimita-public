from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from automation.stream_highlights import connect, render_clip, select_candidates
from automation.stream_publish import schedule, next_daily_slot, refresh_status, flush_social_events
from datetime import datetime, timezone


class StreamHighlightsTests(unittest.TestCase):
    def test_social_outbox_signs_exact_body_and_marks_only_acceptance(self):
        import hashlib
        import hmac
        with tempfile.TemporaryDirectory() as root:
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO social_outbox(id,payload) VALUES('event','{\"kind\":\"published\"}')")
                def receive(request, timeout):
                    headers = dict(request.header_items())
                    stamp = headers["X-mimita-timestamp"]
                    expected = hmac.new(b"s" * 32, stamp.encode() + b"." + request.data, hashlib.sha256).hexdigest()
                    self.assertEqual(headers["Authorization"], "Bearer " + expected)
                    from unittest.mock import MagicMock
                    response = MagicMock()
                    response.__enter__.return_value.status = 202
                    return response
                with patch.dict("os.environ", {"MIMITA_SOCIAL_EVENTS_URL": "https://example.test/api/social-events",
                                                "MIMITA_SOCIAL_EVENTS_SECRET": "s" * 32}), \
                     patch("urllib.request.urlopen", side_effect=receive) as send:
                    flush_social_events(db, {})
                    flush_social_events(db, {})
                    self.assertEqual(send.call_count, 1)
                self.assertIsNotNone(db.execute("SELECT sent FROM social_outbox").fetchone()[0])

    def test_only_confirmed_publications_enter_social_outbox(self):
        with tempfile.TemporaryDirectory() as root:
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state,title,post_id) "
                           "VALUES('clip','source',0,10,'scheduled','Title','post')")
                with patch("automation.stream_publish.api_request", return_value={
                    "media": ["video"], "providers": [
                        {"network": "instagram", "status": "PUBLISHED",
                         "publicUrl": "https://www.instagram.com/reel/abc/"},
                        {"network": "tiktok", "status": "SCHEDULED"}]}):
                    refresh_status(db, "clip", {})
                    refresh_status(db, "clip", {})
                self.assertEqual(db.execute("SELECT COUNT(*) FROM social_outbox").fetchone()[0], 1)

    def test_daily_slots_reserve_seven_and_roll_to_next_day(self):
        with tempfile.TemporaryDirectory() as root:
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                now = datetime(2027, 1, 1, tzinfo=timezone.utc)
                config = {"daily_target": 7, "schedule_delay_minutes": 0}
                slots = []
                for i in range(8):
                    slot = next_daily_slot(db, config, now)
                    slots.append(slot)
                    db.execute("INSERT INTO clips(id,source_id,start,end,state,scheduled) "
                               "VALUES(?,'source',0,10,'uncertain',?)", (str(i), slot.isoformat()))
                self.assertEqual(len({s.date() for s in slots[:7]}), 1)
                self.assertGreater(slots[7].date(), slots[6].date())
                self.assertEqual(len(set(slots)), 8)

    def test_candidates_have_context_and_do_not_overlap(self):
        levels = [100.0] * 180
        for peak in (30, 95, 150):
            levels[peak] = 2000
        segments = [{"start": 27, "end": 34, "text": "What? That was funny!"}]
        clips = select_candidates(levels, segments, 180, 3)
        self.assertEqual(len(clips), 3)
        self.assertTrue(any("speech" in c["reason"].lower() for c in clips))
        ordered = sorted(clips, key=lambda c: c["start"])
        self.assertTrue(all(a["end"] < b["start"] for a, b in zip(ordered, ordered[1:])))
        self.assertTrue(all(0 <= c["start"] < c["end"] <= 180 for c in clips))

    def test_silent_audio_does_not_create_clips(self):
        self.assertEqual(select_candidates([0.0] * 100, [], 100), [])

    def test_unapproved_library_music_is_never_added(self):
        with tempfile.TemporaryDirectory() as root:
            brand = Path(root) / "brand.webm"
            brand.write_bytes(b"brand")
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state) VALUES('clip','source',0,10,'candidate')")
                db.commit()
                def fake_render(plan):
                    self.assertIsNone(plan.background_music)
                    plan.output_path.write_bytes(b"video")
                with patch("automation.stream_highlights.render_video", side_effect=fake_render), \
                     patch("automation.stream_highlights.has_audio_stream", return_value=True), \
                     patch("automation.stream_highlights.get_duration", return_value=10):
                    render_clip(db, "clip", {"data_dir": root, "branding": str(brand), "approved_music_ids": []})
                self.assertEqual(db.execute("SELECT music_id FROM clips WHERE id='clip'").fetchone()[0], -1)

    def test_scheduling_requires_approval(self):
        with tempfile.TemporaryDirectory() as root:
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state) VALUES('clip','source',0,10,'rendered')")
                config = {"metricool": {"networks": ["instagram"]}}
                with patch("automation.stream_publish.credentials", return_value=("token", "user", "brand")):
                    with self.assertRaisesRegex(ValueError, "approved"):
                        schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)

    def test_failed_upload_does_not_send_post(self):
        with tempfile.TemporaryDirectory() as root:
            output = Path(root) / "clip.mp4"
            output.write_bytes(b"video")
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state,output,music_id) "
                           "VALUES('clip','source',0,10,'approved',?,-1)", (str(output),))
                config = {"metricool": {"networks": ["instagram"]}}
                with patch("automation.stream_publish.credentials", return_value=("token", "user", "brand")), \
                     patch("automation.stream_publish.upload_media", side_effect=ValueError("not configured")), \
                     patch("automation.stream_publish.api_request") as request:
                    with self.assertRaisesRegex(ValueError, "not configured"):
                        schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)
                    request.assert_not_called()
                self.assertEqual(db.execute("SELECT state FROM clips WHERE id='clip'").fetchone()[0], "approved")

    def test_schedule_is_not_repeated_after_submission(self):
        with tempfile.TemporaryDirectory() as root:
            output = Path(root) / "clip.mp4"
            output.write_bytes(b"video")
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state,output,title,music_id) "
                           "VALUES('clip','source',0,10,'approved',?,'A clip',-1)", (str(output),))
                db.commit()
                config = {"metricool": {"networks": ["instagram"]}}
                with patch("automation.stream_publish.credentials", return_value=("token", "user", "brand")), \
                     patch("automation.stream_publish.upload_media", return_value="https://example.com/clip.mp4"), \
                     patch("automation.stream_publish.api_request", side_effect=[
                         {"id": "123"}, {"media": ["https://example.com/clip.mp4"], "providers": []}
                     ]) as request:
                    schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)
                    with self.assertRaisesRegex(ValueError, "approved"):
                        schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)
                    self.assertEqual(request.call_count, 2)
                self.assertEqual(db.execute("SELECT state FROM clips WHERE id='clip'").fetchone()[0], "scheduled")

    def test_ambiguous_submission_is_not_retried(self):
        with tempfile.TemporaryDirectory() as root:
            output = Path(root) / "clip.mp4"
            output.write_bytes(b"video")
            with connect({"data_dir": root}) as db:
                db.execute("INSERT INTO sources(id,path,state) VALUES('source','source.mp4','analyzed')")
                db.execute("INSERT INTO clips(id,source_id,start,end,state,output,title,music_id) "
                           "VALUES('clip','source',0,10,'approved',?,'A clip',-1)", (str(output),))
                db.commit()
                config = {"metricool": {"networks": ["instagram"]}}
                with patch("automation.stream_publish.credentials", return_value=("token", "user", "brand")), \
                     patch("automation.stream_publish.upload_media", return_value="https://example.com/clip.mp4"), \
                     patch("automation.stream_publish.api_request", side_effect=RuntimeError("timeout")) as request:
                    with self.assertRaisesRegex(RuntimeError, "timeout"):
                        schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)
                    with self.assertRaisesRegex(ValueError, "approved"):
                        schedule(db, "clip", "2099-01-01T12:00:00+00:00", config)
                    self.assertEqual(request.call_count, 1)
                self.assertEqual(db.execute("SELECT state FROM clips WHERE id='clip'").fetchone()[0], "uncertain")


if __name__ == "__main__":
    unittest.main()
