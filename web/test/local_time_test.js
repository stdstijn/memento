// Run with: node --test web/test/local_time_test.js
const test = require('node:test');
const assert = require('node:assert');

const {
    posixOffset,
    timeZoneRule,
    phoneTimeZoneRule,
    sleepAfterPortalSeconds,
    calendarDaysBetween,
} = require('../js/local_time.js');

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

const HOUR = 3600;
const NIGHT = { start: 22, end: 6 };

// Dates are built from local parts, so these hold in whatever zone the machine runs in.
function at(day, hour, minute) {
    return new Date(2026, 11, day, hour, minute, 0);
}

test('without quiet hours the sleep is the interval', () => {
    assert.strictEqual(sleepAfterPortalSeconds(at(1, 23, 0), 6 * HOUR, null), 6 * HOUR);
});

test('an interval that ends outside the quiet hours is kept', () => {
    assert.strictEqual(sleepAfterPortalSeconds(at(1, 12, 0), 6 * HOUR, NIGHT), 6 * HOUR);
});

test('an interval that ends inside the quiet hours is stretched to their end', () => {
    // 20:00 + 3 h = 23:00, which is quiet, so the wake moves to 06:00: 10 h in all.
    assert.strictEqual(sleepAfterPortalSeconds(at(1, 20, 0), 3 * HOUR, NIGHT), 10 * HOUR);
});

test('a whole-day interval in the quiet band sleeps two calendar days', () => {
    // 23:00 + 24 h = 23:00 the next day, quiet, so 06:00 the day after: 31 h.
    const now = at(1, 23, 0);
    const seconds = sleepAfterPortalSeconds(now, 24 * HOUR, NIGHT);

    assert.strictEqual(seconds, 31 * HOUR);
    assert.strictEqual(calendarDaysBetween(now, new Date(now.getTime() + seconds * 1000)), 2);
});

test('calendar days count dates, not 24-hour spans', () => {
    assert.strictEqual(calendarDaysBetween(at(1, 8, 0), at(1, 23, 59)), 0);
    assert.strictEqual(calendarDaysBetween(at(1, 23, 59), at(2, 0, 1)), 1);
    assert.strictEqual(calendarDaysBetween(at(1, 0, 0), at(3, 0, 0)), 2);
    assert.strictEqual(calendarDaysBetween(at(30, 12, 0), new Date(2027, 0, 2, 12, 0, 0)), 3);
});
