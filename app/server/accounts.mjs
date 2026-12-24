import { randomBytes, scrypt, timingSafeEqual } from 'node:crypto';
import { mkdirSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { DatabaseSync } from 'node:sqlite';
import { promisify } from 'node:util';

const derive = promisify(scrypt);
const sessionSeconds = 8 * 60 * 60;
const cookie = (token, age) => `cpp_session=${token}; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=${age}`;

export function createAccounts() {
    const directory = process.env.CODE_SIMILARITY_DATA_DIR ?? join(process.env.LOCALAPPDATA ?? homedir(), '.code-similarity');
    mkdirSync(directory, { recursive: true, mode: 0o700 });
    const db = new DatabaseSync(join(directory, 'accounts.sqlite'));
    db.exec('CREATE TABLE IF NOT EXISTS accounts (username TEXT PRIMARY KEY, salt TEXT NOT NULL, hash BLOB NOT NULL) STRICT');
    const find = db.prepare('SELECT salt, hash FROM accounts WHERE username = ?');
    const insert = db.prepare('INSERT INTO accounts VALUES (?, ?, ?) ON CONFLICT(username) DO NOTHING');
    const sessions = new Map();
    let attempts = 0;
    let windowEnds = 0;
    let active = 0;

    function session(req) {
        const token = req.headers.cookie?.match(/(?:^|;\s*)cpp_session=([\w-]{43})(?=;|$)/)?.[1];
        const record = sessions.get(token);
        if (record && record.expires <= Date.now()) {
            sessions.delete(token);
            return { token };
        }
        return { token, username: record?.username };
    }

    return async function handleAccount(req, res, local, readJson, json) {
        const path = req.url;
        const current = session(req);
        if (req.method === 'GET' && path === '/api/account') return json(res, 200, { username: current.username ?? null });
        if (req.method !== 'POST' || !['/api/account/register', '/api/account/login', '/api/account/logout'].includes(path)) {
            return json(res, 404, { error: 'Not found.' });
        }
        if (req.headers.origin !== `http://${local}`) return json(res, 403, { error: 'Use the local homepage to manage accounts.' });
        if (path === '/api/account/logout') {
            sessions.delete(current.token);
            res.setHeader('Set-Cookie', cookie('', 0));
            return json(res, 200, { username: null });
        }

        const now = Date.now();
        if (now >= windowEnds) {
            attempts = 0;
            windowEnds = now + 60_000;
        }
        if (attempts >= 15 || active >= 2) return json(res, 429, { error: 'Too many account requests. Try again shortly.' });
        attempts++;
        active++;
        try {
            const body = await readJson(req, 4096);
            const username = typeof body?.username === 'string' ? body.username.trim().toLowerCase() : '';
            const password = body?.password;
            const registering = path.endsWith('/register');
            if (!/^[a-z0-9_]{3,30}$/.test(username) || typeof password !== 'string' || password.length > 128 || password.length < (registering ? 7 : 1)) {
                return json(res, 400, { error: 'Use a 3–30 character username (letters, numbers, underscores) and a 7–128 character password.' });
            }
            const saved = registering ? null : find.get(username);
            const salt = saved?.salt ?? randomBytes(16).toString('hex');
            const hash = await derive(password, salt, 64, { N: 2 ** 16, r: 8, p: 2, maxmem: 96 * 1024 * 1024 });
            if (registering) {
                if (!insert.run(username, salt, hash).changes) return json(res, 409, { error: 'That username is already taken.' });
            } else if (!saved || !timingSafeEqual(hash, saved.hash)) {
                return json(res, 401, { error: 'Incorrect username or password.' });
            }

            sessions.delete(current.token);
            for (const [token, record] of sessions) if (record.expires <= now) sessions.delete(token);
            if (sessions.size >= 256) sessions.delete(sessions.keys().next().value);
            const token = randomBytes(32).toString('base64url');
            sessions.set(token, { username, expires: Date.now() + sessionSeconds * 1000 });
            res.setHeader('Set-Cookie', cookie(token, sessionSeconds));
            return json(res, 200, { username });
        } finally {
            active--;
        }
    };
}
