// The page's scripts share one global scope, which node --check cannot see: a name declared
// twice, or a name used while a script loads before the script that defines it, only fails in
// the browser. This loads the scripts in the order portal.html lists them, against a stand-in
// document, and fails on any error they raise while loading.

const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const webFolder = path.join(__dirname, '..');

// An object that accepts any property, call or construction, like an element nobody looks at.
function makeStandIn() {
    const target = function () {};
    return new Proxy(target, {
        get(_, property) {
            if (property === Symbol.iterator) {
                return function* () {};
            }
            if (property === Symbol.toPrimitive) {
                return () => '';
            }
            if (property === 'then') {
                return undefined;
            }
            return makeStandIn();
        },
        set() {
            return true;
        },
        apply() {
            return makeStandIn();
        },
        construct() {
            return makeStandIn();
        },
    });
}

function makeContext() {
    const document = {
        getElementById: () => makeStandIn(),
        querySelector: () => makeStandIn(),
        querySelectorAll: () => [],
        addEventListener() {},
    };
    const context = {
        document,
        location: { host: 'memento.home.arpa' },
        Option: function () {},
        fetch: () => Promise.reject(new Error('no network in this test')),
        console,
        setTimeout,
        clearTimeout,
        performance,
        TextEncoder,
        Blob,
        URL,
        FormData,
        Image: function () {},
        IntersectionObserver: function () {},
        XMLHttpRequest: function () {},
        window: makeStandIn(),
    };

    return vm.createContext(context);
}

function scriptsInPageOrder() {
    const html = fs.readFileSync(path.join(webFolder, 'portal.html'), 'utf8');

    return Array.from(html.matchAll(/<script src="\/([\w./]+)"><\/script>/g), (match) => match[1]);
}

function stylesheetsInPageOrder() {
    const html = fs.readFileSync(path.join(webFolder, 'portal.html'), 'utf8');

    return Array.from(html.matchAll(/<link rel="stylesheet" href="\/([\w./]+)">/g), (match) => match[1]);
}

// The files in a folder of web/, as the page names them ('css/base.css').
function filesIn(folder, extension) {
    return fs
        .readdirSync(path.join(webFolder, folder))
        .filter((name) => name.endsWith(extension))
        .map((name) => folder + '/' + name);
}

test('the page lists its scripts', () => {
    assert.ok(scriptsInPageOrder().length > 0);
});

test('every script in js/ is loaded by the page', () => {
    const listed = scriptsInPageOrder();
    const present = filesIn('js', '.js');

    assert.deepStrictEqual([...present].sort(), [...listed].sort());
});

test('every stylesheet in css/ is linked by the page', () => {
    const listed = stylesheetsInPageOrder();
    const present = filesIn('css', '.css');

    assert.ok(listed.length > 0);
    assert.deepStrictEqual([...present].sort(), [...listed].sort());
});

test('the scripts load together in the page order', () => {
    const context = makeContext();

    for (const name of scriptsInPageOrder()) {
        const code = fs.readFileSync(path.join(webFolder, name), 'utf8');
        assert.doesNotThrow(() => vm.runInContext(code, context, { filename: name }), name);
    }
});
