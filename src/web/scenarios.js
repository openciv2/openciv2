// A scenario of the player's, chosen as its folder (the page's Add a
// scenario), into the game's Scenario folder in the browser's storage: the
// scenario's files stay together there, those its author made to be copied
// over the game's (1EXTRA_FILES, EXTRA_FILES) too, which the game reads from there while
// the scenario is played (docs/EXTRAS.md, src/platform/files.c).

const slash = (p) => p.lastIndexOf('/');
const dirOf = (p) => (slash(p) < 0 ? '' : p.slice(0, slash(p)));
const baseOf = (p) => p.slice(slash(p) + 1);

// what the game never reads: the author's papers, MIDI music, programs
const UNREAD = /\.(pdf|docx?|rtf|html?|url|lnk|jpe?g|png|bmp|midi?|zip|7z|rar|exe|bat|db)$|(^|\/)(\.[^/]*|__MACOSX\/.*)$/i;

// A folder's name for the game: its paths are at most 128 bytes long
export function folderName(name) {
    const s = name.normalize('NFC').replace(/[\\/:*?"<>|\x00-\x1f]/g, '').replace(/\s+/g, ' ').trim().slice(0, 40)
        .replace(/[. ]+$/, '');
    return s || 'Scenario';
}

// The scenarios in a chosen folder.  names: its files' paths, the folder's
// own name first ("Dune/Dune2.scn"); existing: the store's paths.  Each
// folder with a .SCN in it is a scenario, with all that is under it (a
// folder holding several scenarios' folders gives them all).
// -> [{name, files: [[index in names, path in the game's folder]]}]
export function findScenarios(names, existing = []) {
    const paths = names.map((n) => n.replace(/\\/g, '/').split('/').filter((p) => p && p !== '.' && p !== '..').join('/'));
    const roots = [];
    for (const d of [...new Set(paths.filter((p) => /\.scn$/i.test(p)).map(dirOf))].sort((a, b) => a.length - b.length))
        if (!roots.some((r) => d.startsWith(r + '/')) && d)
            roots.push(d);
    const lower = new Map(existing.map((k) => [k.toLowerCase(), k]));
    // (in the case of the folders already there: the browser's file names
    // tell cases apart, the game's do not)
    const dirs = new Map();
    for (const k of existing)
        for (let d = dirOf(k); d; d = dirOf(d))
            dirs.set(d.toLowerCase(), d);
    const known = (to) => {
        for (let d = dirOf(to); d; d = dirOf(d))
            if (dirs.has(d.toLowerCase()))
                return dirs.get(d.toLowerCase()) + to.slice(d.length);
        return to;
    };
    const home = existing.map((k) => k.split('/')).find((p) => p.length > 1 && p[0].toLowerCase() === 'scenario');
    const under = home ? home[0] : 'Scenario';
    return roots.map((root) => {
        const name = folderName(baseOf(root)), files = [];
        paths.forEach((p, i) => {
            if (!p.startsWith(root + '/') || UNREAD.test(p))
                return;
            const to = under + '/' + name + p.slice(root.length);
            files.push([i, lower.get(to.toLowerCase()) || known(to)]);
        });
        return {name, files};
    });
}

// files: the folder's (File objects), progress(done, of) -> the scenarios'
// names, [] where the folder has none
export async function addScenarios(store, files, progress = () => {}) {
    const found = findScenarios(files.map((f) => f.webkitRelativePath || f.name), await store.keys());
    const all = found.flatMap((s) => s.files);
    let batch = [], size = 0, n = 0;
    for (const [i, to] of all) {
        const data = new Uint8Array(await files[i].arrayBuffer());
        batch.push([to, data, files[i].lastModified]);
        size += data.length;
        n++;
        if (size > 16 << 20) {
            progress(n, all.length);
            await store.putMany(batch);
            batch = [];
            size = 0;
        }
    }
    if (batch.length)
        await store.putMany(batch);
    if (all.length) {
        // (theirs, not the player's saved games: saves.js)
        const had = (await store.getMeta('scenarios')) || {};
        for (const [i, to] of all)
            had[to.toLowerCase()] = files[i].lastModified;
        await store.setMeta('scenarios', had);
    }
    return found.map((s) => s.name);
}
