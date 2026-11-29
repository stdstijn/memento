// Run with: node --test web/local_time_test.js
const test = require('node:test');
const assert = require('node:assert');

const { posixOffset, timeZoneRule, phoneTimeZoneRule } = require('./local_time.js');

const YEAR = 2026;

// The rule Node derives for a real zone from its own zone database.
function ruleFor(zone) {
    const saved = process.env.TZ;
    process.env.TZ = zone;

    try {
        return timeZoneRule(YEAR, (moment) => -new Date(moment).getTimezoneOffset());
    } finally {
        if (saved === undefined) {
            delete process.env.TZ;
        } else {
            process.env.TZ = saved;
        }
    }
}

test('offsets are written west of UTC', () => {
    assert.strictEqual(posixOffset(60), '-1');
    assert.strictEqual(posixOffset(-300), '5');
    assert.strictEqual(posixOffset(345), '-5:45');
    assert.strictEqual(posixOffset(-210), '3:30');
    assert.strictEqual(posixOffset(0), '0');
});

test('central Europe switches on the last Sundays of March and October', () => {
    assert.strictEqual(ruleFor('Europe/Amsterdam'), 'STD-1DST-2,M3.5.0/2,M10.5.0/3');
});

test('the United States switch on the second Sunday of March and the first of November', () => {
    assert.strictEqual(ruleFor('America/New_York'), 'STD5DST4,M3.2.0/2,M11.1.0/2');
});

test('a southern zone starts summer time late in the year', () => {
    assert.strictEqual(ruleFor('Australia/Sydney'), 'STD-10DST-11,M10.1.0/2,M4.1.0/3');
});

test('Ireland is read from its offsets, standard in winter', () => {
    assert.strictEqual(ruleFor('Europe/Dublin'), 'STD0DST-1,M3.5.0/1,M10.5.0/2');
});

test('zones without summer time get one offset', () => {
    assert.strictEqual(ruleFor('Asia/Tokyo'), 'STD-9');
    assert.strictEqual(ruleFor('Asia/Kathmandu'), 'STD-5:45');
    assert.strictEqual(ruleFor('UTC'), 'STD0');
});

test('half-hour summer time and switch times are written with minutes', () => {
    assert.strictEqual(ruleFor('Australia/Lord_Howe'), 'STD-10:30DST-11,M10.1.0/2,M4.1.0/2');
});

test('the longest rules fit the frame', () => {
    const zones = ['Pacific/Chatham', 'America/St_Johns', 'Australia/Lord_Howe'];

    for (const zone of zones) {
        const rule = ruleFor(zone);

        assert.ok(rule.length <= 47, zone + ': ' + rule);
        assert.match(rule, /^[A-Za-z0-9+\-:,./<>]+$/);
    }
});

test('a made-up zone with odd switch times is read exactly', () => {
    // UTC+2, and UTC+3 from 1 May 01:30 UTC to 15 Sep 22:15 UTC.
    const start = Date.UTC(YEAR, 4, 1, 1, 30);
    const end = Date.UTC(YEAR, 8, 15, 22, 15);
    const offsetAt = (moment) => {
        if (moment >= start && moment < end) {
            return 180;
        }

        return 120;
    };

    // 1 May 2026 is a Friday, the first of the month; 16 Sep 01:15 local is a Wednesday.
    assert.strictEqual(timeZoneRule(YEAR, offsetAt), 'STD-2DST-3,M5.1.5/3:30,M9.3.3/1:15');
});

test('the phone rule uses the current zone', () => {
    assert.match(phoneTimeZoneRule(), /^STD/);
});
