import { execFile } from 'node:child_process';
import { constants } from 'node:fs';
import { access, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { promisify } from 'node:util';
import { fileURLToPath } from 'node:url';
import { createAccounts } from './accounts.mjs';

const run = promisify(execFile);
const project = fileURLToPath(new URL('../../CodeSimilarityWeb/', import.meta.url));
const publicDirectory = new URL('../public/', import.meta.url);
const analyzer = process.argv[2] ?? join(project, 'x64', 'Debug', 'CodeSimilarityWeb.exe');
const limit = 256 * 1024;
const requestLimit = 12 * limit + 1024; // JSON can escape each source byte as six bytes.
const host = '127.0.0.1';
const port = Number(process.env.PORT ?? 3000);

try {
    await access(analyzer, constants.X_OK);
} catch (error) {
    console.error(`Analyzer unavailable: ${analyzer}\nBuild it first using the README instructions.`, error.message);
    process.exit(1);
}

const assets = new Map(await Promise.all([
    ['/', 'index.html', 'text/html; charset=utf-8'],
    ['/workspace', 'workspace.html', 'text/html; charset=utf-8'],
    ['/features', 'features.html', 'text/html; charset=utf-8'],
    ['/how-it-works', 'how-it-works.html', 'text/html; charset=utf-8'],
    ['/about', 'about.html', 'text/html; charset=utf-8'],
    ['/app.js', 'app.js', 'text/javascript; charset=utf-8'],
    ['/theme.js', 'theme.js', 'text/javascript; charset=utf-8'],
    ['/account.js', 'account.js', 'text/javascript; charset=utf-8'],
    ['/request.js', 'request.js', 'text/javascript; charset=utf-8'],
    ['/style.css', 'style.css', 'text/css; charset=utf-8']
].map(async ([route, file, type]) => [route, [type, await readFile(new URL(file, publicDirectory))]])));
const examples = await Promise.all(['p1_sort_original.cpp', 'p2_sort_renamed.cpp'].map(
    name => readFile(join(project, 'samples', name), 'utf8')
));

class RequestError extends Error {
    constructor(status, message) {
        super(message);
        this.status = status;
    }
}

async function readJson(req, maxBytes) {
    if (req.headers['content-type']?.split(';')[0].trim() !== 'application/json') {
        throw new RequestError(415, 'Send the sources as JSON.');
    }
    if (Number(req.headers['content-length']) > maxBytes) {
        throw new RequestError(413, 'Request is too large.');
    }
    const chunks = [];
    let bytes = 0;
    for await (const chunk of req.iterator({ destroyOnReturn: false })) {
        bytes += chunk.length;
        if (bytes > maxBytes) throw new RequestError(413, 'Request is too large.');
        chunks.push(chunk);
    }
    try {
        return JSON.parse(Buffer.concat(chunks).toString('utf8'));
    } catch (error) {
        if (!(error instanceof SyntaxError)) throw error;
        throw new RequestError(400, 'Invalid JSON.');
    }
}

async function readSources(req) {
    const body = await readJson(req, requestLimit);
    const sources = [body?.first, body?.second];
    if (sources.some(source => typeof source !== 'string')) {
        throw new RequestError(400, 'Provide both C++ sources as text.');
    }
    if (sources.some(source => Buffer.byteLength(source) > limit)) {
        throw new RequestError(413, 'Each C++ source must be 256 KiB or smaller.');
    }
    return sources;
}

async function compare([first, second]) {
    const dir = await mkdtemp(join(tmpdir(), 'cpp-similarity-'));
    try {
        const one = join(dir, 'first.cpp');
        const two = join(dir, 'second.cpp');
        await writeFile(one, first);
        await writeFile(two, second);
        const { stdout } = await run(analyzer, ['--json', one, two], {
            windowsHide: true,
            timeout: 10_000,
            maxBuffer: 8 * 1024 * 1024
        });
        return JSON.parse(stdout);
    } finally {
        await rm(dir, { recursive: true });
    }
}

function send(res, status, type, body, connectPolicy = '') {
    res.writeHead(status, {
        'Content-Type': type,
        'Content-Security-Policy': `default-src 'self'; base-uri 'none'; frame-ancestors 'none'${connectPolicy}`,
        'X-Content-Type-Options': 'nosniff',
        'Cache-Control': 'no-store'
    });
    res.end(body);
}

function json(res, status, value) {
    send(res, status, 'application/json; charset=utf-8', JSON.stringify(value));
}

let active = 0;
const handleAccount = createAccounts();
const server = createServer({ requestTimeout: 15_000 }, async (req, res) => {
    const local = `${host}:${server.address().port}`;
    if (req.headers.host !== local && req.headers.host !== `localhost:${server.address().port}`) {
        return json(res, 403, { error: 'Use the local address printed by the server.' });
    }
    if (req.url === '/api/account' || req.url.startsWith('/api/account/')) {
        try {
            return await handleAccount(req, res, req.headers.host, readJson, json);
        } catch (error) {
            if (error instanceof RequestError) return json(res, error.status, { error: error.message });
            console.error('Account request failed:', error.name);
            return json(res, 500, { error: 'The local account request failed.' });
        }
    }
    if (req.method === 'GET') {
        const asset = assets.get(req.url);
        if (asset) return send(res, 200, ...asset, req.url === '/workspace' ? "; connect-src 'self' https:" : '');
        if (req.url === '/api/examples') return json(res, 200, { first: examples[0], second: examples[1] });
    }
    if (req.method !== 'POST' || req.url !== '/api/compare') {
        return json(res, 404, { error: 'Not found.' });
    }
    if (req.headers.origin && req.headers.origin !== `http://${req.headers.host}`) {
        return json(res, 403, { error: 'Cross-origin comparisons are not allowed.' });
    }
    if (active >= 4) return json(res, 503, { error: 'The analyzer is busy. Try again shortly.' });

    active++;
    try {
        json(res, 200, await compare(await readSources(req)));
    } catch (error) {
        if (error instanceof RequestError) {
            json(res, error.status, { error: error.message });
        } else {
            // Do not log request content or return local paths to the browser.
            console.error('Comparison failed:', error.message);
            json(res, 500, { error: 'The C++ analyzer failed. Check the server terminal.' });
        }
    } finally {
        active--;
    }
});

server.listen(port, host, () => console.log(`C++ similarity analyzer: http://${host}:${server.address().port}`));
