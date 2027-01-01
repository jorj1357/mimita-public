"""R-STREAM-HIGHLIGHTS-01. Loopback-only review and scheduling page."""
from __future__ import annotations

import html
import mimetypes
import re
import secrets
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlencode, urlparse

from automation.stream_highlights import (connect, event, render_clip, save_approved_music,
                                          save_config_fields, validate_feed)
from core.music_library import load_music
from automation.stream_publish import refresh_status, schedule


def start_review(config: dict, port: int = 8765):
    token = secrets.token_urlsafe(32)

    class Handler(BaseHTTPRequestHandler):
        def allowed(self):
            return self.headers.get("Host", "").split(":")[0] in {"localhost", "127.0.0.1"}

        def reply(self, status, content, content_type="text/html; charset=utf-8"):
            data = content.encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            if not self.allowed():
                return self.reply(403, "Forbidden")
            route = urlparse(self.path)
            with connect(config) as db:
                if route.path == "/feeds":
                    entries = []
                    for index, feed in enumerate(config.get("feeds", [])):
                        url = html.escape(feed["url"], quote=True)
                        entries.append(f'<p>{html.escape(feed["platform"])} · {url}</p>'
                            f'<form method="post" action="/feeds"><input type="hidden" name="token" value="{token}">'
                            f'<input type="hidden" name="remove" value="{index}"><button>Remove feed</button></form>')
                    return self.reply(200, '<!doctype html><meta charset="utf-8"><h1>Stream feeds</h1>'
                        '<p>Add your own channel VOD feed. Use one feed per simulcast to avoid duplicates.</p>'
                        + "".join(entries) + f'<form method="post" action="/feeds"><input type="hidden" name="token" value="{token}">'
                        '<select name="platform"><option value="youtube">YouTube</option><option value="twitch">Twitch</option></select>'
                        '<input name="url" type="url" required placeholder="https://www.youtube.com/@handle/streams">'
                        '<label><input type="checkbox" name="owned" required> This is my channel</label>'
                        '<button>Add feed</button></form><p><a href="/">Back to clips</a></p>')
                if route.path == "/settings":
                    settings = config.get("metricool", {})
                    networks = settings.get("networks", [])
                    boxes = "".join(f'<label><input type="checkbox" name="network" value="{n}" '
                                    f'{"checked" if n in networks else ""}>{n}</label>'
                                    for n in ("instagram", "tiktok", "youtube", "facebook"))
                    kids = settings.get("network_data", {}).get("youtube", {}).get("madeForKids")
                    privacy = settings.get("network_data", {}).get("tiktok", {}).get("privacyOption", "")
                    options = "".join(f'<option value="{v}" {"selected" if v == privacy else ""}>{v or "Choose"}</option>'
                                      for v in ("", "PUBLIC_TO_EVERYONE", "MUTUAL_FOLLOW_FRIENDS", "SELF_ONLY",
                                                "FOLLOWER_OF_CREATOR"))
                    kid_options = "".join(f'<option value="{v}" {"selected" if flag is kids else ""}>{label}</option>'
                                          for v, flag, label in (("", None, "Choose"), ("true", True, "Yes"),
                                                                 ("false", False, "No")))
                    checked = "checked" if config.get("auto_schedule") else ""
                    put = html.escape(settings.get("media_put_base", ""), quote=True)
                    public = html.escape(settings.get("media_public_base", ""), quote=True)
                    return self.reply(200, '<!doctype html><meta charset="utf-8"><h1>Metricool settings</h1>'
                        '<p>Credentials are supplied through environment variables on the watcher machine.</p>'
                        f'<form method="post" action="/settings"><input type="hidden" name="token" value="{token}">'
                        f'<fieldset><legend>Networks</legend>{boxes}</fieldset>'
                        f'<label>Daily clip target (UTC) <input name="daily" type="number" min="1" max="24" value="{int(config.get("daily_target", 7))}"></label>'
                        f'<label>YouTube made for kids <select name="kids">{kid_options}</select></label>'
                        f'<label>TikTok privacy <select name="privacy">{options}</select></label>'
                        f'<p><label>HTTPS media PUT base <input name="put" size="60" value="{put}"></label></p>'
                        f'<p><label>Public HTTPS media base <input name="public" size="60" value="{public}"></label></p>'
                        f'<label><input type="checkbox" name="auto" {checked}> Automatically schedule new renders</label>'
                        '<label><input type="checkbox" name="consent"> I authorize automatic scheduling if enabled</label>'
                        '<button>Save settings</button></form><p><a href="/">Back to clips</a></p>')
                if route.path == "/music":
                    escape = lambda x: html.escape(str(x), quote=True)
                    approved = set(config.get("approved_music_ids", []))
                    entries = []
                    for track in load_music():
                        if Path(track.path).is_file():
                            checked = "checked" if track.id in approved else ""
                            entries.append(f'<label><input type="checkbox" name="track" value="{track.id}" {checked}>'
                                           f'{escape(track.name)}</label>')
                    return self.reply(200, '<!doctype html><meta charset="utf-8"><h1>Approved music</h1>'
                        '<p>Select only tracks you have rights to use on your chosen platforms.</p>'
                        f'<form method="post" action="/music"><input type="hidden" name="token" value="{token}">'
                        + "".join(entries) + '<p><label><input type="checkbox" name="confirm" required>'
                        'I confirm the selected tracks are authorized.</label></p>'
                        '<button>Save approved tracks</button></form><p><a href="/">Back to clips</a></p>')
                if route.path.startswith("/video/"):
                    clip = db.execute("SELECT output FROM clips WHERE id=?",
                                      (route.path.removeprefix("/video/"),)).fetchone()
                    if not clip or not clip["output"] or not Path(clip["output"]).is_file():
                        return self.reply(404, "Video unavailable")
                    return self.video(Path(clip["output"]))
                if route.path != "/":
                    return self.reply(404, "Not found")
                clips = db.execute("SELECT clips.*,sources.path AS source_path FROM clips "
                                   "JOIN sources ON sources.id=clips.source_id "
                                   "ORDER BY clips.updated DESC LIMIT 100").fetchall()
                errors = db.execute("SELECT path,error,state FROM sources WHERE state IN "
                                    "('failed','analyzing') ORDER BY updated DESC LIMIT 20").fetchall()
                sources = db.execute("SELECT path,state FROM sources ORDER BY updated DESC LIMIT 20").fetchall()
                events = db.execute("SELECT event,entity,detail FROM events ORDER BY id DESC LIMIT 20").fetchall()
            escape = lambda x: html.escape(str(x or ""), quote=True)
            message = escape(parse_qs(route.query).get("message", [""])[0])
            page = ["""<!doctype html><html><head><meta charset="utf-8"><title>MiMITA stream highlights</title>
            <style>body{font:16px system-ui;background:#15151b;color:#eee;max-width:1000px;margin:32px auto;padding:0 16px}
            article{background:#24242e;padding:18px;margin:18px 0;border-radius:12px}
            video{width:min(380px,100%);display:block}input,button{font:inherit;padding:8px;margin:4px}
            input{max-width:95%;background:#17171c;color:white;border:1px solid #777}
            button{cursor:pointer}small{color:#bbb}label{display:block}</style></head><body>
            <h1>MiMITA stream highlights</h1><p>Review clips, edit text, and schedule approved exports.</p>
            <p><a href="/music">Manage approved music</a> · <a href="/feeds">Manage stream feeds</a> ·
            <a href="/settings">Metricool settings</a></p>""",
                    f"<p>{message}</p>"]
            for error in errors:
                page.append(f"<p>{escape(error['state'])} · {escape(error['path'])} · {escape(error['error'])}</p>")
            page.append("<details><summary>Recent sources</summary>")
            for source in sources:
                page.append(f"<p>{escape(source['state'])} · {escape(source['path'])}</p>")
            page.append("</details><details><summary>Recent activity</summary>")
            for entry in events:
                page.append(f"<p>{escape(entry['event'])} · {escape(entry['entity'])} · {escape(entry['detail'])}</p>")
            page.append("</details>")
            for clip in clips:
                ident = escape(clip["id"])
                page.append(f"<article><h2>{escape(clip['title'])}</h2>"
                            f"<small>{escape(clip['state'])} · {clip['start']:.1f}–{clip['end']:.1f}s · "
                            f"{escape(clip['source_path'])}</small><p>{escape(clip['reason'])}</p>")
                if clip["output"]:
                    page.append(f'<video controls preload="none" src="/video/{ident}"></video>')
                if clip["error"]:
                    page.append(f"<p>{escape(clip['error'])}</p>")
                if clip["post_id"]:
                    page.append(f"<p>Metricool ID {escape(clip['post_id'])} · {escape(clip['scheduled'])}</p>")
                hidden = (f'<input type="hidden" name="token" value="{token}">'
                          f'<input type="hidden" name="id" value="{ident}">')
                if clip["state"] in {"candidate", "render_failed", "rendered", "approved"}:
                    checked = "checked" if clip["music_id"] == -1 else ""
                    page.append(f'<form method="post" action="/action">{hidden}'
                        f'<label>Post title <input name="title" size="55" value="{escape(clip["title"])}"></label>'
                        f'<label>Scrolling text <input name="overlay" size="55" value="{escape(clip["overlay"])}"></label>'
                        f'<label><input type="checkbox" name="no_music" {checked}> No music</label>'
                        '<button name="action" value="save">Save text and music</button></form>')
                    page.append(f'<form method="post" action="/action">{hidden}'
                        '<button name="action" value="render">Render preview</button>'
                        '<button name="action" value="reject">Reject</button>'
                        + ('<button name="action" value="approve">Approve</button>' if clip["state"] == "rendered" else "")
                        + '</form>')
                if clip["state"] == "approved":
                    page.append(f'<form method="post" action="/action">{hidden}'
                        '<label>Future time in UTC <input name="when" type="datetime-local" required></label>'
                        '<button name="action" value="schedule">Schedule in Metricool</button></form>')
                if clip["post_id"]:
                    page.append(f'<form method="post" action="/action">{hidden}'
                                '<button name="action" value="refresh">Refresh Metricool status</button></form>')
                page.append("</article>")
            if not clips:
                page.append("<p>No candidates yet. Run a scan or add a finished recording.</p>")
            return self.reply(200, "".join(page) + "</body></html>")

        def video(self, path: Path):
            size = path.stat().st_size
            start, end = 0, size - 1
            match = re.fullmatch(r"bytes=(\d+)-(\d*)", self.headers.get("Range", ""))
            if match:
                start = int(match[1])
                end = min(int(match[2]) if match[2] else end, end)
                if start > end:
                    return self.reply(416, "Invalid range")
            self.send_response(206 if match else 200)
            self.send_header("Content-Type", mimetypes.guess_type(path)[0] or "video/mp4")
            self.send_header("Accept-Ranges", "bytes")
            self.send_header("Content-Length", str(end - start + 1))
            if match:
                self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
            self.end_headers()
            with path.open("rb") as stream:
                stream.seek(start)
                remaining = end - start + 1
                while remaining:
                    block = stream.read(min(1024 * 1024, remaining))
                    if not block:
                        break
                    self.wfile.write(block)
                    remaining -= len(block)

        def do_POST(self):
            if not self.allowed() or self.path not in {"/action", "/music", "/feeds", "/settings"}:
                return self.reply(403, "Forbidden")
            size = int(self.headers.get("Content-Length", 0))
            if size > 16384:
                return self.reply(413, "Request too large")
            form = parse_qs(self.rfile.read(size).decode(), keep_blank_values=True)
            values = {k: v[0] for k, v in form.items()}
            if not secrets.compare_digest(values.get("token", ""), token):
                return self.reply(403, "Forbidden")
            if self.path == "/settings":
                try:
                    networks = form.get("network", [])
                    if not set(networks) <= {"instagram", "tiktok", "youtube", "facebook"}:
                        raise ValueError("Unknown network")
                    auto = "auto" in values
                    daily = int(values.get("daily", config.get("daily_target", 7)))
                    if not 1 <= daily <= 24:
                        raise ValueError("Daily target must be between 1 and 24")
                    if auto and "consent" not in values:
                        raise ValueError("Confirm automatic scheduling")
                    from urllib.parse import urlparse
                    for name in ("put", "public"):
                        url = values.get(name, "").strip()
                        parsed = urlparse(url)
                        if url and (parsed.scheme != "https" or not parsed.hostname or parsed.username
                                    or parsed.password or parsed.query or parsed.fragment):
                            raise ValueError("Media endpoints must be HTTPS URLs without credentials")
                    settings = dict(config.get("metricool", {}))
                    network_data = dict(settings.get("network_data", {}))
                    kids, privacy = values.get("kids", ""), values.get("privacy", "")
                    if kids:
                        network_data["youtube"] = {"madeForKids": kids == "true"}
                    else:
                        network_data.pop("youtube", None)
                    if privacy:
                        network_data["tiktok"] = {"privacyOption": privacy}
                    else:
                        network_data.pop("tiktok", None)
                    settings.update(networks=networks, network_data=network_data,
                                    media_put_base=values.get("put", "").strip(),
                                    media_public_base=values.get("public", "").strip())
                    if auto and (not networks or not settings["media_put_base"] or not settings["media_public_base"]):
                        raise ValueError("Configure networks and media hosting before enabling automatic scheduling")
                    save_config_fields(config, {"metricool": settings, "auto_schedule": auto, "daily_target": daily})
                    message = "Metricool settings saved"
                except Exception as exc:
                    message = str(exc)[:300]
                self.send_response(303)
                self.send_header("Location", "/?" + urlencode({"message": message}))
                self.end_headers()
                return
            if self.path == "/feeds":
                try:
                    feeds = list(config.get("feeds", []))
                    if "remove" in values:
                        index = int(values["remove"])
                        if not 0 <= index < len(feeds):
                            raise ValueError("Unknown feed")
                        feeds.pop(index)
                    else:
                        if "owned" not in values:
                            raise ValueError("Confirm channel ownership")
                        platform, url = values.get("platform", ""), values.get("url", "").strip()
                        validate_feed(platform, url)
                        feed = {"platform": platform, "url": url}
                        if feed not in feeds:
                            feeds.append(feed)
                    save_config_fields(config, {"feeds": feeds})
                    message = "Stream feeds updated"
                except Exception as exc:
                    message = str(exc)[:300]
                self.send_response(303)
                self.send_header("Location", "/?" + urlencode({"message": message}))
                self.end_headers()
                return
            if self.path == "/music":
                try:
                    if "confirm" not in values:
                        raise ValueError("Confirm music authorization first")
                    save_approved_music(config, [int(value) for value in form.get("track", [])])
                    message = "Approved music updated"
                except Exception as exc:
                    message = str(exc)[:300]
                self.send_response(303)
                self.send_header("Location", "/?" + urlencode({"message": message}))
                self.end_headers()
                return
            ident, action = values.get("id", ""), values.get("action", "")
            try:
                with connect(config) as db:
                    clip = db.execute("SELECT * FROM clips WHERE id=?", (ident,)).fetchone()
                    if not clip:
                        raise ValueError("Unknown clip")
                    editable = {"candidate", "render_failed", "rendered", "approved"}
                    if action == "save" and clip["state"] in editable:
                        overlay = values.get("overlay", "")[:160]
                        music = -1 if "no_music" in values else (None if clip["music_id"] == -1 else clip["music_id"])
                        changed = overlay != clip["overlay"] or music != clip["music_id"]
                        title = values.get("title", "").strip()[:200]
                        if not title:
                            raise ValueError("Post title is required")
                        with db:
                            db.execute("UPDATE clips SET title=?,overlay=?,music_id=?,state=?,updated=? WHERE id=?",
                                (title, overlay, music, "candidate" if changed else "rendered"
                                 if clip["state"] == "approved" else clip["state"], time.time(), ident))
                            if changed:
                                db.execute("UPDATE clips SET output=NULL,plan=NULL WHERE id=?", (ident,))
                            event(db, "clip.edited", ident)
                    elif action == "render":
                        render_clip(db, ident, config)
                    elif action == "approve" and clip["state"] == "rendered":
                        with db:
                            db.execute("UPDATE clips SET state='approved',updated=? WHERE id=?", (time.time(), ident))
                            event(db, "clip.approved", ident)
                    elif action == "reject" and clip["state"] in editable:
                        with db:
                            db.execute("UPDATE clips SET state='rejected',updated=? WHERE id=?", (time.time(), ident))
                            event(db, "clip.rejected", ident)
                    elif action == "schedule":
                        schedule(db, ident, values.get("when", "") + "+00:00", config)
                    elif action == "refresh":
                        refresh_status(db, ident, config)
                    else:
                        raise ValueError("Action is unavailable for this clip")
                message = "Saved"
            except Exception as exc:
                message = str(exc)[:300]
            self.send_response(303)
            self.send_header("Location", "/?" + urlencode({"message": message}))
            self.end_headers()

        def log_message(self, *_args):
            pass

    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    print(f"Review page http://127.0.0.1:{server.server_port}", flush=True)
    return server
