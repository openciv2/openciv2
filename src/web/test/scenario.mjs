// A scenario's folder added on the start screen (docs/BROWSER.md, Adding a
// scenario): build/web served, opened in Chrome's headless shell with a
// fresh profile and no copy of the game.  A made-up folder first: one with
// no .SCN refused with a line saying so, then one with a scenario in it:
// its files (its 1EXTRA_FILES too, its papers not) kept under Scenario/ in
// the browser's storage and found in the game's files once it is started,
// its video known by its size only (read when the game opens it).
// Given a real scenario's folder: that one, begun in the game (its name
// typed in the file dialog), screenshots in run/web-scenario to look at.
//
//   tools/toolchain/node/bin/node src/web/test/scenario.mjs [FOLDER]

import {writeFileSync, mkdirSync, rmSync, readdirSync} from 'node:fs';
import {join, basename, resolve} from 'node:path';
import {ROOT, serve, browser, tmpDir, settler, clickPlay} from './cdp.mjs';

const OUT = join(ROOT, 'run', 'web-scenario');
const REAL = process.argv[2] && resolve(process.argv[2]);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const log = (...a) => console.log('scenario:', ...a);

async function main() {
    rmSync(OUT, {recursive: true, force: true});
    mkdirSync(OUT, {recursive: true});
    const work = tmpDir('web-scenario-');
    const server = await serve();
    const url = `http://127.0.0.1:${server.address().port}/`;
    const b = await browser(join(work.path, 'profile'), [1024, 768], url);
    const errors = [];
    b.on((m) => {
        if (m.method === 'Runtime.exceptionThrown')
            errors.push(JSON.stringify(m.params.exceptionDetails).slice(0, 500));
    });
    const {send} = b;
    const evaluate = async (expr) => (await send('Runtime.evaluate', {expression: expr, awaitPromise: true,
                                                                       returnByValue: true})).result.value;
    const waitFor = async (expr, ms, what) => {
        const end = performance.now() + ms;
        while (performance.now() < end) {
            const v = await evaluate(expr);
            if (v)
                return v;
            await sleep(100);
        }
        throw new Error('timed out: ' + what + ' (' + await evaluate('window.civ2Status') + ')');
    };
    const shot = async (name) => {
        const r = await send('Page.captureScreenshot', {format: 'png'});
        writeFileSync(join(OUT, name + '.png'), Buffer.from(r.data, 'base64'));
        log('shot ' + name);
    };
    const key = async (code, vk, text) => {
        await send('Input.dispatchKeyEvent', {type: 'rawKeyDown', code, key: text || code, windowsVirtualKeyCode: vk});
        if (text)
            await send('Input.dispatchKeyEvent', {type: 'char', text, key: text});
        await send('Input.dispatchKeyEvent', {type: 'keyUp', code, key: text || code, windowsVirtualKeyCode: vk});
    };
    const add = async (dir) => {
        await evaluate('window.civ2Scenarios = null');
        const {result} = await send('Runtime.evaluate', {expression: 'document.getElementById("add-scenario")'});
        await send('DOM.setFileInputFiles', {objectId: result.objectId, files: [dir]});
        await waitFor('window.civ2Scenarios || /Could not/.test(window.civ2Status)', 300000, 'the scenario kept');
        const said = await evaluate('window.civ2Status');
        log(`${basename(dir)}: ${said}`);
        return {names: await evaluate('window.civ2Scenarios'), said};
    };
    try {
        await send('Runtime.enable');
        await send('Page.enable');
        await send('Emulation.setDeviceMetricsOverride', {width: 1024, height: 768, deviceScaleFactor: 1, mobile: false});
        await send('Page.navigate', {url});
        await waitFor('window.civ2Start', 20000, 'the start screen');
        let dir = REAL, name = REAL && basename(REAL);
        if (!REAL) {
            const none = join(work.path, 'Nothing');
            mkdirSync(none);
            writeFileSync(join(none, 'readme.txt'), 'x');
            const r = await add(none);
            if (!r.names || r.names.length || !/no scenario in that folder/.test(r.said))
                throw new Error('a folder without a scenario was not refused: ' + r.said);
            name = 'Made Up';
            dir = join(work.path, name);
            mkdirSync(join(dir, '1EXTRA_FILES', 'VIDEO'), {recursive: true});
            writeFileSync(join(dir, 'MADEUP.SCN'), 'a scenario');
            writeFileSync(join(dir, 'RULES.TXT'), 'rules');
            writeFileSync(join(dir, 'README.PDF'), 'papers');
            writeFileSync(join(dir, '1EXTRA_FILES', 'VIDEO', 'OPENING.AVI'), 'a video');
        }
        const r = await add(dir);
        if (!r.names || r.names.length !== 1 || !/Scenario added/.test(r.said))
            throw new Error('the scenario was not added: ' + r.said);
        name = r.names[0];
        await shot('1-start');
        await send('Emulation.setDeviceMetricsOverride', {width: 390, height: 844, deviceScaleFactor: 1, mobile: false});
        await shot('2-narrow');
        if (await evaluate('document.documentElement.scrollWidth > innerWidth'))
            throw new Error('the start screen scrolls sideways on a narrow page');
        await send('Emulation.setDeviceMetricsOverride', {width: 1024, height: 768, deviceScaleFactor: 1, mobile: false});
        // (the music the page decodes: each file's size, first bytes and length in seconds, or why not)
        await evaluate(`{
            window.civ2Decoded = [];
            const decode = BaseAudioContext.prototype.decodeAudioData;
            BaseAudioContext.prototype.decodeAudioData = function (bytes, ...rest) {
                const is = [bytes.byteLength, String.fromCharCode(...new Uint8Array(bytes, 0, 4))];
                const p = decode.call(this, bytes, ...rest);
                p.then((b) => window.civ2Decoded.push([...is, b.duration]), (e) => window.civ2Decoded.push([...is, String(e)]));
                return p;
            };
        }`);
        await clickPlay(send);
        await waitFor('window.civ2Fs && document.getElementById("front").hidden', 120000, 'the game\'s first picture');
        const settle = settler(evaluate, 250);
        await settle(2000, 30000);
        const files = await evaluate(`[...window.civ2Fs.files.keys()].filter((k) => k.startsWith('/civ2/Scenario/'))
            .map((k) => [k.slice(15), !window.civ2Fs.files.get(k).data])`);
        log(`${files.length} files in the game: ` + files.slice(0, 5).map((f) => f[0]).join(', '));
        if (!REAL) {
            const want = JSON.stringify([[name + '/1EXTRA_FILES/VIDEO/OPENING.AVI', true], [name + '/MADEUP.SCN', false],
                                         [name + '/RULES.TXT', false]]);
            if (JSON.stringify(files.sort((x, y) => (x[0] < y[0] ? -1 : 1))) !== want)
                throw new Error('the scenario\'s files: ' + JSON.stringify(files) + ', expected ' + want);
        } else {
            for (let i = 0; i < 3; i++) {       // Begin Scenario
                await key('ArrowDown', 40);
                await sleep(200);
            }
            await shot('3-menu');
            await key('Enter', 13);
            await settle(1500, 15000);
            await shot('4-dialog');
            const scn = readdirSync(REAL).find((f) => /\.scn$/i.test(f));
            for (const ch of `scenario\\${name}\\${scn}`.toLowerCase()) {
                const [code, vk] = {'\\': ['Backslash', 220], '.': ['Period', 190], ' ': ['Space', 32], '-': ['Minus', 189]}[ch] ||
                    [(/[0-9]/.test(ch) ? 'Digit' : 'Key') + ch.toUpperCase(), ch.toUpperCase().charCodeAt(0)];
                await key(code, vk, ch);
            }
            await sleep(500);
            await shot('5-typed');
            await key('Enter', 13);
            for (let i = 6; i < 16; i++) {
                await settle(2500, 60000);
                await shot(String(i).padStart(2, '0'));
                await key('Enter', 13);
            }
            // Advisors, its second item: the High Council, there with HD graphics
            // only if the scenario brings its videos
            const click = async (x, y) => {
                for (const type of ['mouseMoved', 'mousePressed', 'mouseReleased'])
                    await send('Input.dispatchMouseEvent', {type, x, y, button: type === 'mouseMoved' ? 'none' : 'left',
                                                            clickCount: type === 'mouseMoved' ? 0 : 1});
            };
            await click(206, 10);
            await sleep(1000);
            await shot('16-advisors');
            await click(250, 48);
            for (let i = 17; i < 22; i++) {
                await sleep(i === 17 ? 2500 : 600);
                if (i === 18)
                    await click(315, 395);      // the military advisor speaks
                await shot(i + '-council');
            }
            log('music decoded: ' + JSON.stringify(await evaluate('window.civ2Decoded')));
            log('memory: ' + Math.round((await evaluate('performance.memory.usedJSHeapSize')) / 1e6) + ' MB of the page\'s heap');
        }
        if (errors.length)
            throw new Error('page exceptions: ' + errors.join('; '));
        log(REAL ? 'played: look at run/web-scenario (whether the scenario began is not checked)' : 'passed');
    } finally {
        await b.close();
        server.close();
        work.remove();
    }
}

main().then(() => process.exit(0), (e) => {
    console.error('scenario: FAILED:', e.stack || e.message);
    process.exit(1);
});
