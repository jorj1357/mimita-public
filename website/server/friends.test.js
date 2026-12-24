import test from "node:test"
import assert from "node:assert/strict"
import { PGlite } from "@electric-sql/pglite"
import { FRIENDS_LIST_QUERY } from "./friends.js"

test("friend activity is limited to accepted, unblocked friends", async () => {
    const db = new PGlite()
    try {
        await db.exec(`
            CREATE TABLE users(id bigint, username text, display_name text, avatar_url text,
                supporter_tier text, role text, last_seen_at timestamptz, deleted_at timestamptz);
            CREATE TABLE friendships(requester_id bigint, addressee_id bigint, status text, accepted_at timestamptz);
            CREATE TABLE game_stats(user_id bigint, total_xp int, gold int, lifetime_player_kills int, lifetime_deaths int);
            CREATE TABLE blocks(blocker_id bigint, blocked_id bigint);
            INSERT INTO users(id, username, last_seen_at) VALUES
                (1, 'me', now()), (2, 'recent', now()), (3, 'old', now() - interval '1 hour'),
                (4, 'pending', now()), (5, 'blocked', now()), (6, 'unknown', null);
            INSERT INTO friendships VALUES
                (1, 2, 'accepted', now()), (3, 1, 'accepted', now()),
                (1, 4, 'pending', null), (1, 5, 'accepted', now()), (1, 6, 'accepted', now());
            INSERT INTO blocks VALUES (5, 1);
        `)
        const result = await db.query(FRIENDS_LIST_QUERY, [1])
        assert.equal(Number(result.rows[0].id), 2)
        assert.deepEqual(result.rows.map(row => [Number(row.id), row.website_active]).sort((a, b) => a[0] - b[0]), [
            [2, true], [3, false], [6, false]
        ])
    } finally { await db.close() }
})
