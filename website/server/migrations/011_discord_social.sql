-- Discord authorized social layer: links, short-lived presence leases and join references.

CREATE TABLE IF NOT EXISTS discord_account_links (
    user_id BIGINT PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
    discord_user_id TEXT NOT NULL UNIQUE,
    discord_username TEXT NOT NULL DEFAULT '',
    refresh_token_enc TEXT NOT NULL DEFAULT '',
    access_token_enc TEXT NOT NULL DEFAULT '',
    token_expires_at TIMESTAMPTZ,
    linked_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP,
    revoked_at TIMESTAMPTZ,
    updated_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS social_guest_sessions (
    token_hash TEXT PRIMARY KEY,
    created_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP,
    expires_at TIMESTAMPTZ NOT NULL
);

CREATE TABLE IF NOT EXISTS social_presence_sessions (
    id BIGSERIAL PRIMARY KEY,
    identity TEXT NOT NULL,
    user_id BIGINT REFERENCES users(id) ON DELETE CASCADE,
    session_id TEXT NOT NULL,
    state TEXT NOT NULL DEFAULT 'menu' CHECK (state IN ('menu', 'playing')),
    room_code TEXT NOT NULL DEFAULT '',
    host_session_id_hash TEXT NOT NULL DEFAULT '',
    map TEXT NOT NULL DEFAULT '',
    gamemode TEXT NOT NULL DEFAULT '',
    server_name TEXT NOT NULL DEFAULT '',
    players INT NOT NULL DEFAULT 0,
    max_players INT NOT NULL DEFAULT 0,
    share_details BOOLEAN NOT NULL DEFAULT TRUE,
    allow_friends_join BOOLEAN NOT NULL DEFAULT TRUE,
    allow_discord_join BOOLEAN NOT NULL DEFAULT TRUE,
    visibility TEXT NOT NULL DEFAULT 'visible' CHECK (visibility IN ('visible', 'invisible')),
    protocol_version INT NOT NULL DEFAULT 0,
    last_heartbeat_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP,
    expires_at TIMESTAMPTZ NOT NULL,
    left_at TIMESTAMPTZ,
    UNIQUE(identity, session_id)
);

CREATE INDEX IF NOT EXISTS social_presence_active_idx
    ON social_presence_sessions(expires_at, visibility, left_at);
CREATE INDEX IF NOT EXISTS social_presence_user_idx
    ON social_presence_sessions(user_id, expires_at);
CREATE INDEX IF NOT EXISTS social_presence_room_idx
    ON social_presence_sessions(room_code, expires_at);

CREATE TABLE IF NOT EXISTS social_join_references (
    token_hash TEXT PRIMARY KEY,
    ref_id TEXT NOT NULL,
    room_code TEXT NOT NULL,
    host_user_id BIGINT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    host_session_id_hash TEXT NOT NULL DEFAULT '',
    server_name TEXT NOT NULL DEFAULT '',
    map TEXT NOT NULL DEFAULT '',
    gamemode TEXT NOT NULL DEFAULT '',
    password_protected BOOLEAN NOT NULL DEFAULT FALSE,
    players INT NOT NULL DEFAULT 0,
    max_players INT NOT NULL DEFAULT 0,
    protocol_version INT NOT NULL DEFAULT 0,
    allow_friends_join BOOLEAN NOT NULL DEFAULT TRUE,
    allow_discord_join BOOLEAN NOT NULL DEFAULT TRUE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP,
    expires_at TIMESTAMPTZ NOT NULL,
    revoked_at TIMESTAMPTZ
);

CREATE INDEX IF NOT EXISTS social_join_refs_host_idx
    ON social_join_references(host_user_id, room_code, expires_at);
CREATE INDEX IF NOT EXISTS social_join_refs_expiry_idx
    ON social_join_references(expires_at);
