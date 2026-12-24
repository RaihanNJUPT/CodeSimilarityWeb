import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { createInterface } from 'node:readline';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

async function startServer(t, data) {
    const server = spawn(process.execPath, [fileURLToPath(new URL('../server/server.mjs', import.meta.url))], {
        env: { ...process.env, PORT: '0', CODE_SIMILARITY_DATA_DIR: data },
        stdio: ['ignore', 'pipe', 'inherit']
    });
    const closed = once(server, 'close');
    const stop = async () => { server.kill(); await closed; };
    t.after(stop);
    const lines = createInterface({ input: server.stdout });
    const [line] = await Promise.race([
        once(lines, 'line'),
        closed.then(([code]) => { throw new Error(`Server exited before startup: ${code}`); })
    ]);
    const url = line.match(/http:\/\/127\.0\.0\.1:\d+$/)?.[0];
    assert.ok(url, line);
    return { url, stop };
}

async function testData(t) {
    const data = await mkdtemp(join(tmpdir(), 'cpp-similarity-test-'));
    t.after(() => rm(data, { recursive: true }));
    return data;
}

test('web app serves examples and compares source with the C++ analyzer', { timeout: 15_000 }, async t => {
    const { url, stop } = await startServer(t, await testData(t));
    try {
        const compare = data => fetch(`${url}/api/compare`, {
            method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(data)
        });

        const page = await fetch(url);
        assert.equal(page.status, 200);
        assert.doesNotMatch(page.headers.get('content-security-policy'), /connect-src[^;]*https:/);
        const homepage = await page.text();
        assert.match(homepage, /<a\b[^>]*class="primary home-compare"[^>]*href="\/workspace"[^>]*>(?:(?!<\/a>)[\s\S])*Check Similarity/);
        assert.doesNotMatch(homepage, /id="(?:compare|results)"|src="\/app\.js"/);
        assert.match(homepage, /id="account-button"/);
        assert.match(homepage, /id="settings-button"[^>]*aria-controls="settings"/);
        assert.match(homepage, /<dialog id="settings"[^>]*>[\s\S]*?<select id="settings-theme"/);
        assert.match(homepage, /<select id="settings-font-size"[^>]*>\s*<option value="small">Small<\/option>\s*<option value="medium" selected>Medium<\/option>\s*<option value="large">Large<\/option>/);
        assert.match(homepage, /<dialog id="account"/);
        assert.match(homepage, /src="\/account\.js"/);
        for (const module of ['account.js', 'request.js']) {
            const script = await fetch(`${url}/${module}`);
            assert.equal(script.status, 200);
            assert.match(script.headers.get('content-type'), /^text\/javascript/);
        }
        for (const route of ['/workspace', '/features', '/how-it-works', '/about']) {
            assert.ok(homepage.includes(`href="${route}"`), `Missing Home link to ${route}`);
        }
        assert.match(homepage, /Source preview[\s\S]*?Example pair[\s\S]*?Analysis signals[\s\S]*?Workspace inputs/);
        assert.doesNotMatch(homepage, /Explore what the checker measures|home-workflow|Input two programs/i);

        const workspace = await fetch(`${url}/workspace`);
        assert.equal(workspace.status, 200);
        assert.match(workspace.headers.get('content-type'), /^text\/html/);
        assert.match(workspace.headers.get('content-security-policy'), /connect-src 'self' https:/);
        const workspacePage = await workspace.text();
        assert.doesNotMatch(workspacePage, /id="account(?:-button)?"|src="\/account\.js"/);
        assert.match(workspacePage, /<a href="\/">Home<\/a>/);
        assert.match(workspacePage, /<form id="compare"[^>]*>[\s\S]*?<\/form>\s*<section id="results"/);
        assert.match(workspacePage, /id="examples">Load Examples/);
        assert.match(workspacePage, /Check Similarity/);
        assert.match(workspacePage, /data-import="url"/);
        assert.match(workspacePage, /data-import="github"/);

        const features = await fetch(`${url}/features`);
        assert.equal(features.status, 200);
        assert.match(features.headers.get('content-type'), /^text\/html/);
        const featuresPage = await features.text();
        assert.match(featuresPage, /<h1>What the checker measures<\/h1>/);
        assert.match(featuresPage, /href="\/workspace">Go to the comparison workspace/);
        assert.match(featuresPage, /<a href="\/how-it-works">How It Works<\/a>/);
        assert.equal((await fetch(`${url}/theme.js`)).status, 200);

        const workflow = await fetch(`${url}/how-it-works`);
        assert.equal(workflow.status, 200);
        assert.match(workflow.headers.get('content-type'), /^text\/html/);
        const workflowPage = await workflow.text();
        assert.match(workflowPage, /<h1>How It Works<\/h1>/);
        assert.match(workflowPage, /href="\/workspace">Open the comparison workspace/);

        const about = await fetch(`${url}/about`);
        assert.equal(about.status, 200);
        assert.match(about.headers.get('content-type'), /^text\/html/);
        const aboutPage = await about.text();
        assert.match(aboutPage, /<h1>About the checker<\/h1>/);
        assert.match(aboutPage, /href="\/workspace">Open the comparison workspace/);
        const sample = await (await fetch(`${url}/api/examples`)).json();
        const response = await compare(sample);
        assert.equal(response.status, 200);
        const report = await response.json();
        assert.equal(report.keywordDistance, 0);
        assert.equal(report.combinedDistance.toFixed(4), '0.1439');
        assert.equal(report.verdict, 'VERY SIMILAR');
        assert.ok(report.identifiers.some(([name, x, y]) => name === 'size' && x === 0 && y === 9));

        const pasted = await (await compare({ first: 'int main() { return 0; }', second: 'int main() {}' })).json();
        assert.equal(pasted.keywordDistance, 1);
        assert.deepEqual(pasted.keywords.find(([name]) => name === 'return'), ['return', 1, 0]);
        assert.equal((await compare({ first: sample.first })).status, 400);
        assert.equal((await compare({ first: 'a'.repeat(256 * 1024 + 1), second: '' })).status, 413);
    } finally { await stop(); }
});

test('local accounts persist while sessions can be invalidated', { timeout: 15_000 }, async t => {
    const data = await testData(t);
    let server = await startServer(t, data);
    const account = (path = '', options) => fetch(`${server.url}/api/account${path}`, options);
    const post = (path, body, headers = {}) => account(`/${path}`, {
        method: 'POST', headers: { Origin: server.url, 'Content-Type': 'application/json', ...headers },
        body: JSON.stringify(body)
    });
    const credentials = { username: 'student', password: 'v4!X8qZ' };
    try {
        assert.deepEqual(await (await account()).json(), { username: null });
        assert.equal((await post('register', credentials, { Origin: 'http://example.test' })).status, 403);
        assert.equal((await post('register', { ...credentials, password: credentials.password.slice(0, 6) })).status, 400);
        const registered = await post('register', credentials);
        assert.equal(registered.status, 200);
        const setCookie = registered.headers.get('set-cookie');
        assert.match(setCookie, /HttpOnly; Secure; SameSite=Strict/);
        const Cookie = setCookie.split(';')[0];
        const who = async () => (await (await account('', { headers: { Cookie } })).json()).username;
        assert.equal(await who(), 'student');
        assert.equal((await post('register', credentials)).status, 409);
        assert.equal((await post('login', { ...credentials, password: 'incorrect' })).status, 401);
        assert.equal((await post('logout', undefined, { Cookie })).status, 200);
        assert.equal(await who(), null);
        await server.stop();
        server = await startServer(t, data);
        assert.equal(await who(), null);
        assert.equal((await post('login', credentials)).status, 200);
    } finally { await server.stop(); }
});
