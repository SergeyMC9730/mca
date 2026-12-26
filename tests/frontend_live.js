// Uses Node's vm with minimal DOM/fetch stubs; no packages required.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const elements = new Map();
const listeners = new Map();
let fetchCalls = 0;
let fetchReply = null;
let timers = 0;
let appended = [];

function element(id) {
    if (!elements.has(id)) elements.set(id, {
        id, textContent: '', hidden: false, checked: false, disabled: true, remove() {},
        addEventListener(type, fn) { if (type === 'change') listeners.set(id, fn); },
    });
    return elements.get(id);
}
function fakeResponse(body) {
    return Promise.resolve({ ok: true, status: 200,
        json: () => Promise.resolve(body), text: () => Promise.resolve(JSON.stringify(body)) });
}
const context = vm.createContext({
    console,
    URLSearchParams,
    setTimeout: () => { timers++; return timers; },
    clearTimeout: () => {},
    window: {
        location: { protocol: 'http:', host: 'example.test', search: '', innerHeight: 100, innerWidth: 100 },
        addEventListener() {},
    },
    navigator: { userAgent: 'test' },
    document: {
        getElementById: element,
        querySelector: () => ({ hidden: false }),
        querySelectorAll: () => [],
        createElement: () => ({ appendChild() {}, setAttribute() {}, remove() {}, classList: { add() {}, remove() {}, contains: () => false } }),
        documentElement: { clientHeight: 100, clientWidth: 100 },
    },
    localStorage: { getItem: () => null, setItem: () => {} },
    mcaTrGet: key => key,
    fetch: (url) => { fetchCalls++; return fakeResponse(typeof fetchReply === 'function' ? fetchReply(url) : fetchReply); },
});
context.window.document = context.document;
vm.runInContext(fs.readFileSync(path.join(__dirname, '..', 'web', 'mca-logic.js'), 'utf8'), context);
const run = code => vm.runInContext(code, context);

const html = fs.readFileSync(path.join(__dirname, '..', 'web', 'index.html'), 'utf8');
assert.match(html, /id="mca-realtime-toggle" disabled/);
assert.match(html, /id="mca-realtime-toggle"[^>]*disabled>/);
assert.doesNotMatch(html, /id="mca-realtime-toggle"[^>]*checked/);

(async () => {
    // Initial availability check must leave live updates off and start no polling.
    fetchReply = { enabled: true, cursor: 7 };
    await context.mcaLiveInit();
    assert.equal(context.mca_state.live_enabled, false);
    assert.equal(element('mca-realtime-toggle').checked, false);
    assert.equal(element('mca-realtime-toggle').disabled, false);
    assert.equal(timers, 0);
    assert.ok(listeners.has('mca-realtime-toggle'));
    assert.equal(element('mca-realtime-status').textContent, 'mca.live.off');

    // Server without realtime support keeps the control disabled.
    elements.clear();
    listeners.clear();
    fetchReply = { enabled: false, cursor: 0 };
    await context.mcaLiveInit();
    assert.equal(element('mca-realtime-toggle').disabled, true);
    assert.equal(element('mca-realtime-status').textContent, 'mca.live.unavailable');

    // Live append only when viewing the page end; deduplicate fetched ids.
    context.mcaAppendChat = value => appended.push(value);
    context.mca_state.live_enabled = true;
    context.mca_state.view_kind = 'date';
    context.mca_state.selected_year = '26';
    context.mca_state.selected_month = '12';
    context.mca_state.selected_day = '26';
    context.mca_state.listing_complete = true;
    context.mca_state.live_rendered = new Set(['26.12.26_0']);
    context.mca_state.live_pending = [
        { id: '26.12.26_0', message: 'S Old 2000000000 duplicate\n', y: 26, m: 12, d: 26 },
        { id: '26.12.26_50', message: 'S New 2000000001 hello\n', y: 26, m: 12, d: 26 },
    ];
    context.mcaLiveFlushPending();
    assert.deepEqual(JSON.parse(JSON.stringify(appended)), [
        ['S New 2000000001 hello', ['26.12.26_50']],
    ]);
    assert.ok(context.mca_state.live_rendered.has('26.12.26_50'));

    // Updates wait for the end of the page rather than appearing in a wrong position.
    appended = [];
    context.mca_state.listing_complete = false;
    context.mca_state.live_pending = [{ id: '26.12.26_80', message: 'S New 2000000002 later\n', y: 26, m: 12, d: 26 }];
    context.mcaLiveFlushPending();
    assert.equal(appended.length, 0);
    assert.equal(context.mca_state.live_pending.length, 1);
    context.mca_state.listing_complete = true;
    context.mcaLiveFlushPending();
    assert.equal(appended.length, 1);

    // Polling uses the current filter and cursor, applies bans, appends, and rearms.
    appended = [];
    timers = 0;
    context.mca_state.live_enabled = true;
    context.mca_state.live_generation++;
    context.mca_state.live_cursor = 10;
    context.mca_state.live_rendered = new Set();
    context.mca_state.live_pending = [];
    context.mca_state.banlist = [];
    fetchReply = url => {
        assert.match(url, /get_updates\?since=10&y=26&m=12&d=26/);
        return { enabled: true, reset: false, cursor: 12, records: [
            { id: '26.12.26_99', message: 'E Bad 2000000003 was hit with the banhammer\n', y: 26, m: 12, d: 26, ban: 1 },
            { id: '26.12.26_120', message: 'S Good 2000000004 hi\n', y: 26, m: 12, d: 26 },
        ] };
    };
    await context.mcaLivePoll();
    assert.equal(context.mca_state.live_cursor, 12);
    assert.deepEqual(JSON.parse(JSON.stringify(context.mca_state.banlist)), ['Bad']);
    assert.equal(appended.length, 1);
    assert.equal(appended[0].length, 3);
    assert.equal(timers, 1);

    // Username filter preserves the query mapping used by get_user_logs.
    context.mca_state.view_kind = 'user';
    context.mca_state.search_username = 'Some.User';
    context.mca_state.sort_alg = 0;
    assert.equal(context.mcaLiveRecordMatches({ message: 'S some_user 1 hi\n' }), true);
    console.log('frontend live checks passed');
})().catch(err => { console.error(err); process.exit(1); });
