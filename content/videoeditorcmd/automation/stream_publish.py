"""R-STREAM-HIGHLIGHTS-01. Explicit Metricool scheduling and status reconciliation."""
from __future__ import annotations

import http.client
import hashlib
import hmac
import json
import os
import ssl
import time
import urllib.error
import urllib.request
from datetime import datetime, timedelta, timezone
from pathlib import Path
from urllib.parse import quote, urlencode, urlparse

from automation.stream_highlights import event

API = "https://app.metricool.com/api/v2/scheduler/posts"


def credentials(config: dict) -> tuple[str, str, str]:
    values = tuple(os.environ.get(config.get(key, default), "") for key, default in (
        ("token_env", "METRICOOL_USER_TOKEN"), ("user_id_env", "METRICOOL_USER_ID"),
        ("brand_id_env", "METRICOOL_BRAND_ID")))
    if not all(values):
        raise ValueError("Set the configured Metricool token, user ID and brand ID environment variables")
    return values


def upload_media(path: Path, config: dict) -> str:
    """PUT to explicitly configured HTTPS hosting; the public URL must remain stable."""
    upload = config.get("media_put_base", "").rstrip("/")
    public = config.get("media_public_base", "").rstrip("/")
    if not upload or not public:
        raise ValueError("Configure media_put_base and media_public_base for public video hosting")
    target = urlparse(upload)
    if target.scheme != "https" or not target.hostname or target.query or target.fragment:
        raise ValueError("Media upload base must be an HTTPS URL without query or fragment")
    if urlparse(public).scheme != "https" or not urlparse(public).hostname:
        raise ValueError("Public media base must be HTTPS")
    name = quote(path.name, safe="")
    headers = {"Content-Type": "video/mp4", "Content-Length": str(path.stat().st_size)}
    token = os.environ.get(config.get("media_token_env", "MIMITA_MEDIA_TOKEN"), "")
    if token:
        headers["Authorization"] = "Bearer " + token
    connection = http.client.HTTPSConnection(target.hostname, target.port, timeout=180,
                                             context=ssl.create_default_context())
    try:
        connection.putrequest("PUT", target.path.rstrip("/") + "/" + name)
        for key, value in headers.items():
            connection.putheader(key, value)
        connection.endheaders()
        with path.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                connection.send(block)
        response = connection.getresponse()
        response.read()
        if not 200 <= response.status < 300:
            raise RuntimeError(f"Media upload returned HTTP {response.status}")
    finally:
        connection.close()
    return public + "/" + name


def api_request(config: dict, method: str, body: dict | None = None, post_id: str = "") -> dict:
    token, user_id, brand_id = credentials(config)
    query = urlencode({"userId": user_id, "blogId": brand_id})
    url = API + ("/" + quote(post_id, safe="") if post_id else "") + "?" + query
    request = urllib.request.Request(url, method=method,
        data=json.dumps(body).encode() if body is not None else None,
        headers={"X-Mc-Auth": token, "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            return json.load(response)
    except urllib.error.HTTPError as exc:
        raise RuntimeError(f"Metricool returned HTTP {exc.code}") from None
    except urllib.error.URLError:
        raise RuntimeError("Metricool connection failed") from None


def schedule(db, clip_id: str, when: str, config: dict) -> None:
    settings = config.get("metricool", {})
    networks = settings.get("networks", [])
    if not networks or any(n not in {"instagram", "tiktok", "youtube", "facebook"} for n in networks):
        raise ValueError("Configure target Metricool networks")
    network_data = settings.get("network_data", {})
    if "youtube" in networks and "madeForKids" not in network_data.get("youtube", {}):
        raise ValueError("Set youtube madeForKids in metricool.network_data")
    if "tiktok" in networks and "privacyOption" not in network_data.get("tiktok", {}):
        raise ValueError("Set tiktok privacyOption in metricool.network_data")
    credentials(settings)
    when_dt = datetime.fromisoformat(when.replace("Z", "+00:00"))
    if when_dt.tzinfo is None or when_dt <= datetime.now(timezone.utc):
        raise ValueError("Schedule time must be in the future and include a timezone")
    clip = db.execute("SELECT * FROM clips WHERE id=?", (clip_id,)).fetchone()
    if not clip or clip["state"] != "approved" or not clip["output"]:
        raise ValueError("Only approved rendered clips can be scheduled")
    if clip["music_id"] != -1 and clip["music_id"] not in config.get("approved_music_ids", []):
        raise ValueError("This clip's music is not on the approved list. Re-render with no music or approve the track.")
    output = Path(clip["output"])
    if not output.is_file():
        raise FileNotFoundError("Rendered video missing")
    # Claim before network operations so two clicks cannot create two posts.
    with db:
        changed = db.execute("UPDATE clips SET state='scheduling',scheduled=?,updated=? WHERE id=? AND state='approved'",
                             (when_dt.isoformat(), time.time(), clip_id)).rowcount
        if not changed:
            raise ValueError("Clip is already being scheduled")
    sent = False
    try:
        media = upload_media(output, settings)
        utc = when_dt.astimezone(timezone.utc).replace(tzinfo=None).isoformat(timespec="seconds")
        body = {"publicationDate": {"dateTime": utc, "timezone": "UTC"},
                "text": clip["title"], "providers": [{"network": n} for n in networks],
                "media": [media], "saveExternalMediaFiles": True, "autoPublish": True, "draft": False}
        if "instagram" in networks:
            body["instagramData"] = {"type": "REEL"}
        if "facebook" in networks:
            body["facebookData"] = {"type": "REEL"}
        if "youtube" in networks:
            body["youtubeData"] = {"type": "short", "title": clip["title"][:100]}
        for network in networks:
            if network in network_data:
                body.setdefault(network + "Data", {}).update(network_data[network])
        # A timeout after this point may have created a post. Never blindly retry.
        sent = True
        result = api_request(settings, "POST", body)
        post_id = str(result.get("id") or result.get("post", {}).get("id") or "")
        if not post_id:
            raise RuntimeError("Metricool did not return a post ID; check the planner")
        with db:
            db.execute("UPDATE clips SET state='scheduled_unverified',post_id=?,scheduled=?,updated=? WHERE id=?",
                       (post_id, when_dt.isoformat(), time.time(), clip_id))
        refresh_status(db, clip_id, config)
    except Exception as exc:
        with db:
            db.execute("UPDATE clips SET state=?,scheduled=CASE WHEN ? THEN scheduled ELSE NULL END,"
                       "error=?,updated=? WHERE id=? AND post_id IS NULL",
                       ("uncertain" if sent else "approved", sent, str(exc)[:1000], time.time(), clip_id))
            event(db, "post.uncertain" if sent else "post.failed", clip_id, str(exc)[:300])
        raise


def refresh_status(db, clip_id: str, config: dict) -> None:
    clip = db.execute("SELECT * FROM clips WHERE id=?", (clip_id,)).fetchone()
    if not clip or not clip["post_id"]:
        raise ValueError("No Metricool post ID to refresh")
    result = api_request(config.get("metricool", {}), "GET", post_id=clip["post_id"])
    media = result.get("media") or result.get("post", {}).get("media")
    providers = result.get("providers") or result.get("post", {}).get("providers") or []
    status = json.dumps(providers, ensure_ascii=False)[:3000]
    records = providers if isinstance(providers, list) else []
    confirmed = bool(records) and all(isinstance(p, dict) and p.get("status") == "PUBLISHED"
                                      and p.get("publicUrl") for p in records)
    failed = any(isinstance(p, dict) and p.get("status") == "ERROR" for p in records)
    state = ("published" if confirmed else "publish_failed" if failed else
             "scheduled" if media else "scheduled_unverified")
    with db:
        db.execute("UPDATE clips SET state=?,post_status=?,error=?,updated=? WHERE id=?",
                   (state, status,
                    "" if media else "Verify attached media in Metricool", time.time(), clip_id))
        if state != clip["state"]:
            event(db, "post." + state, clip_id, clip["post_id"])
        for provider in records:
            if not isinstance(provider, dict) or provider.get("status") != "PUBLISHED":
                continue
            network = provider.get("network") or provider.get("provider")
            url = provider.get("publicUrl")
            allowed = config.get("social_event_platforms", ["instagram", "tiktok"])
            if network not in allowed or network not in {"youtube", "twitch", "instagram", "tiktok"} or not isinstance(url, str):
                continue
            hosts = {"youtube": {"youtube.com", "www.youtube.com", "youtu.be"},
                     "twitch": {"twitch.tv", "www.twitch.tv"},
                     "instagram": {"instagram.com", "www.instagram.com"},
                     "tiktok": {"tiktok.com", "www.tiktok.com"}}
            parsed = urlparse(url)
            if parsed.scheme != "https" or parsed.hostname not in hosts[network] or parsed.username or parsed.password:
                continue
            ident = hashlib.sha256(url.encode()).hexdigest()
            published = provider.get("publishedAt")
            try:
                datetime.fromisoformat(published.replace("Z", "+00:00"))
            except (ValueError, TypeError, AttributeError):
                published = datetime.now(timezone.utc).isoformat()
            payload = {"platform": network, "kind": "published", "id": ident,
                       "title": clip["title"] or "MiMITA clip", "url": url, "time": published}
            db.execute("INSERT OR IGNORE INTO social_outbox(id,payload) VALUES(?,?)",
                       (ident, json.dumps(payload, separators=(",", ":"), ensure_ascii=False)))


def next_daily_slot(db, config: dict, now: datetime | None = None) -> datetime:
    """Choose a durable UTC slot, counting uncertain submissions as reservations."""
    target = int(config.get("daily_target", 7))
    if not 1 <= target <= 24:
        raise ValueError("daily_target must be between 1 and 24")
    earliest = (now or datetime.now(timezone.utc)) + timedelta(minutes=config.get("schedule_delay_minutes", 60))
    earliest = earliest.astimezone(timezone.utc)
    reserved = []
    for row in db.execute("SELECT scheduled FROM clips WHERE scheduled IS NOT NULL"):
        try:
            stamp = datetime.fromisoformat(row[0]).astimezone(timezone.utc)
            reserved.append(stamp)
        except (ValueError, TypeError):
            continue
    midnight = earliest.replace(hour=0, minute=0, second=0, microsecond=0)
    for day in range(366):
        start = midnight + timedelta(days=day)
        existing = [stamp for stamp in reserved if stamp.date() == start.date()]
        if len(existing) >= target:
            continue
        for index in range(target):
            slot = start + timedelta(seconds=86400 * index // target)
            if slot >= earliest and not any(abs((stamp - slot).total_seconds()) < 86400 / target / 2 for stamp in existing):
                return slot
    raise ValueError("No available daily slot within one year")


def fill_daily_queue(db, config: dict) -> None:
    for clip in db.execute("SELECT id,state FROM clips WHERE state IN ('rendered','approved') "
                           "ORDER BY score DESC,updated").fetchall():
        try:
            slot = next_daily_slot(db, config)
            if clip["state"] == "rendered":
                with db:
                    db.execute("UPDATE clips SET state='approved' WHERE id=? AND state='rendered'", (clip["id"],))
                    event(db, "clip.auto-approved", clip["id"], "Configured auto_schedule")
            schedule(db, clip["id"], slot.isoformat(), config)
        except Exception as exc:
            with db:
                event(db, "auto-schedule.failed", clip["id"], str(exc)[:300])
            break


def flush_social_events(db, config: dict) -> None:
    url = os.environ.get(config.get("social_events_url_env", "MIMITA_SOCIAL_EVENTS_URL"), "")
    secret = os.environ.get(config.get("social_events_secret_env", "MIMITA_SOCIAL_EVENTS_SECRET"), "")
    if not url or len(secret) < 32:
        return
    parsed = urlparse(url)
    if parsed.scheme != "https" or not parsed.hostname or parsed.username or parsed.password:
        raise ValueError("Social events URL must be an HTTPS endpoint")
    for row in db.execute("SELECT id,payload FROM social_outbox WHERE sent IS NULL ORDER BY rowid").fetchall():
        raw = row["payload"].encode("utf-8")
        stamp = str(int(time.time()))
        signature = hmac.new(secret.encode(), stamp.encode() + b"." + raw, hashlib.sha256).hexdigest()
        request = urllib.request.Request(url, data=raw, method="POST", headers={
            "Content-Type": "application/json", "X-MiMITA-Timestamp": stamp,
            "Authorization": "Bearer " + signature})
        try:
            with urllib.request.urlopen(request, timeout=15) as response:
                if response.status != 202:
                    raise RuntimeError("Social event was not accepted")
            with db:
                db.execute("UPDATE social_outbox SET sent=?,error='' WHERE id=?", (time.time(), row["id"]))
                event(db, "social.event.forwarded", row["id"])
        except Exception:
            with db:
                db.execute("UPDATE social_outbox SET error='Delivery failed' WHERE id=?", (row["id"],))
            break
