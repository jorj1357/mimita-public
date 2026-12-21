"""Minimal GitHub Releases REST client for the production publisher.

Tokens come from environment variables at the call site and are never logged.
The base URLs are injectable so local mock HTTP tests can exercise draft upload,
asset verification, publication, and failure cleanup without credentials.
"""

from __future__ import annotations

import hashlib
import json
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path


class GitHubReleaseError(RuntimeError):
    pass


class GitHubReleasesClient:
    def __init__(self, repository: str, token: str, *, api_base: str = "https://api.github.com",
                 upload_base: str = "https://uploads.github.com", timeout: float = 60.0):
        if not repository or "/" not in repository:
            raise GitHubReleaseError("repository must be owner/name")
        if not token:
            raise GitHubReleaseError("GitHub token is required")
        self.repository = repository
        self._token = token
        self.api_base = api_base.rstrip("/")
        self.upload_base = upload_base.rstrip("/")
        self.timeout = timeout

    def _request(self, method: str, url: str, *, data: bytes | None = None,
                 headers: dict[str, str] | None = None, expect_json: bool = True):
        request_headers = {
            "Authorization": f"Bearer {self._token}",
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
            "User-Agent": "MiMITA-Release/1.0",
        }
        if headers:
            request_headers.update(headers)
        request = urllib.request.Request(url, data=data, method=method, headers=request_headers)
        try:
            with urllib.request.urlopen(request, timeout=self.timeout) as response:
                payload = response.read()
                status = getattr(response, "status", 200)
        except urllib.error.HTTPError as error:
            raise GitHubReleaseError(f"GitHub HTTP {error.code} for {method} {url.split('?')[0]}") from error
        except urllib.error.URLError as error:
            raise GitHubReleaseError(f"GitHub unavailable: {error.reason}") from error
        if status not in (200, 201, 204):
            raise GitHubReleaseError(f"GitHub HTTP {status}")
        if not expect_json:
            return payload
        if not payload.strip():
            return {}
        try:
            return json.loads(payload.decode("utf-8"))
        except ValueError as error:
            raise GitHubReleaseError("GitHub returned invalid JSON") from error

    def _api(self, method: str, path: str, payload: dict | None = None):
        data = None if payload is None else json.dumps(payload).encode("utf-8")
        headers = {"Content-Type": "application/json"} if data is not None else None
        return self._request(method, self.api_base + path, data=data, headers=headers)

    def get_release_by_tag(self, tag: str) -> dict | None:
        url = f"{self.api_base}/repos/{self.repository}/releases/tags/{urllib.parse.quote(tag, safe='')}"
        try:
            return self._request("GET", url)
        except GitHubReleaseError as error:
            if "HTTP 404" in str(error):
                return None
            raise

    def create_draft_prerelease(self, *, tag: str, commit: str, name: str, body: str) -> dict:
        return self._api("POST", f"/repos/{self.repository}/releases", {
            "tag_name": tag,
            "target_commitish": commit,
            "name": name,
            "body": body,
            "draft": True,
            "prerelease": True,
        })

    def upload_asset(self, release_id: int, path: Path, asset_name: str | None = None) -> dict:
        name = asset_name or path.name
        query = urllib.parse.urlencode({"name": name})
        url = f"{self.upload_base}/repos/{self.repository}/releases/{release_id}/assets?{query}"
        data = Path(path).read_bytes()
        return self._request("POST", url, data=data, headers={"Content-Type": "application/octet-stream"})

    def download_asset_bytes(self, asset: dict) -> bytes:
        """Download an asset's bytes using the API asset URL."""
        url = str(asset.get("url") or asset.get("browser_download_url") or "")
        if not url:
            raise GitHubReleaseError("GitHub asset has no download URL")
        payload = self._request("GET", url, headers={"Accept": "application/octet-stream"}, expect_json=False)
        expected_size = asset.get("size")
        if expected_size is not None and len(payload) != int(expected_size):
            raise GitHubReleaseError("downloaded GitHub asset size mismatch")
        digest = str(asset.get("digest") or "")
        if digest:
            if digest != "sha256:" + hashlib.sha256(payload).hexdigest():
                raise GitHubReleaseError("downloaded GitHub asset digest mismatch")
        return payload

    def verify_asset(self, asset: dict, expected_size: int, expected_sha256: str) -> None:
        if int(asset.get("size", -1)) != int(expected_size):
            raise GitHubReleaseError("GitHub asset size mismatch")
        digest = str(asset.get("digest") or "")
        if digest:
            if digest != f"sha256:{expected_sha256}":
                raise GitHubReleaseError("GitHub asset digest mismatch")
            return
        # If the mock/API omitted digest, download and verify the bytes.
        payload = self.download_asset_bytes(asset)
        if hashlib.sha256(payload).hexdigest() != expected_sha256:
            raise GitHubReleaseError("downloaded GitHub asset hash mismatch")

    def publish_release(self, release_id: int) -> dict:
        return self._api("PATCH", f"/repos/{self.repository}/releases/{release_id}", {
            "draft": False,
            "prerelease": True,
        })

    def delete_release(self, release_id: int) -> None:
        self._request("DELETE", f"{self.api_base}/repos/{self.repository}/releases/{release_id}", expect_json=False)
