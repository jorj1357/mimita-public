CREATE TABLE IF NOT EXISTS release_notification_preferences (
    user_id BIGINT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    channel TEXT NOT NULL CHECK (channel IN ('stable', 'unstable')),
    enabled BOOLEAN NOT NULL DEFAULT FALSE,
    acknowledged_build_id TEXT NOT NULL DEFAULT '',
    PRIMARY KEY (user_id, channel)
);
