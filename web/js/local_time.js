// The phone's time zone as a POSIX TZ rule for the frame's quiet hours (web/local_time_test.js).
// Browsers know the zone's name but the frame has no zone database, so the rule is derived from
// the offsets the phone reports across one year: "STD-1DST-2,M3.5.0/2,M10.5.0/3".

// ---- Constants ----

// Milliseconds
const MINUTE_MILLISECONDS = 60 * 1000;
const DAY_MILLISECONDS = 24 * 60 * MINUTE_MILLISECONDS;
const MILLISECONDS_PER_SECOND = 1000;

// Seconds
const SECONDS_PER_MINUTE = 60;
const SECONDS_PER_HOUR = 60 * SECONDS_PER_MINUTE;
const SECONDS_PER_DAY = 24 * SECONDS_PER_HOUR;

// Calendar
const MINUTES_PER_HOUR = 60;
const DAYS_PER_WEEK = 7;
const LAST_WEEK = 5;

// ---- POSIX rule text ----

// "-1", "5", "-5:45": POSIX counts hours west of UTC, so the sign is the opposite of the offset.
function posixOffset(eastMinutes) {
    const westMinutes = -eastMinutes;

    if (westMinutes < 0) {
        return '-' + clockText(-westMinutes);
    }

    return clockText(westMinutes);
}

// "2" or "2:30" for minutes after midnight.
function clockText(minutes) {
    const hours = Math.floor(minutes / MINUTES_PER_HOUR);
    const rest = minutes % MINUTES_PER_HOUR;

    if (rest === 0) {
        return String(hours);
    }

    return hours + ':' + String(rest).padStart(2, '0');
}

// ---- Finding the offset changes ----

// The first whole minute in (before, after] with the offset reported at after.
function changeMoment(before, after, offsetAt) {
    const target = offsetAt(after);
    let low = before;
    let high = after;

    while (high - low > MINUTE_MILLISECONDS) {
        const middle = low + Math.floor((high - low) / 2);

        if (offsetAt(middle) === target) {
            high = middle;
        } else {
            low = middle;
        }
    }

    return Math.floor(high / MINUTE_MILLISECONDS) * MINUTE_MILLISECONDS;
}

// Every offset change in the year, each as {moment, from, to}.
function offsetChanges(year, offsetAt) {
    const changes = [];
    const end = Date.UTC(year + 1, 0, 1);
    let previous = Date.UTC(year, 0, 1);

    for (let moment = previous + DAY_MILLISECONDS; moment <= end; moment += DAY_MILLISECONDS) {
        const from = offsetAt(previous);
        const to = offsetAt(moment);

        if (from !== to) {
            changes.push({ moment: changeMoment(previous, moment, offsetAt), from, to });
        }

        previous = moment;
    }

    return changes;
}

// ---- The rule ----

// "M3.5.0/2": the month, the week of the month (5 for the last) and the weekday of a change, and
// its local time on the clock that was valid until then.
function changeRule(change) {
    const local = new Date(change.moment + change.from * MINUTE_MILLISECONDS);
    const month = local.getUTCMonth() + 1;
    const day = local.getUTCDate();
    const daysInMonth = new Date(Date.UTC(local.getUTCFullYear(), month, 0)).getUTCDate();

    let week = Math.ceil(day / DAYS_PER_WEEK);
    if (day + DAYS_PER_WEEK > daysInMonth) {
        week = LAST_WEEK;
    }

    const minutes = local.getUTCHours() * MINUTES_PER_HOUR + local.getUTCMinutes();

    return 'M' + month + '.' + week + '.' + local.getUTCDay() + '/' + clockText(minutes);
}

// The rule for a zone whose east-of-UTC offset in minutes at a moment is offsetAt(ms). A zone
// without exactly one change to summer time and one back in the year gets its January offset only.
function timeZoneRule(year, offsetAt) {
    const changes = offsetChanges(year, offsetAt);

    if (changes.length !== 2) {
        return 'STD' + posixOffset(offsetAt(Date.UTC(year, 0, 1)));
    }

    let start = changes[0];
    let end = changes[1];
    if (start.to < start.from) {
        start = changes[1];
        end = changes[0];
    }

    const offsets = 'STD' + posixOffset(start.from) + 'DST' + posixOffset(start.to);

    return offsets + ',' + changeRule(start) + ',' + changeRule(end);
}

// The rule for the phone's own zone in the current year.
function phoneTimeZoneRule() {
    const offsetAt = (moment) => -new Date(moment).getTimezoneOffset();

    return timeZoneRule(new Date().getFullYear(), offsetAt);
}

// ---- Quiet hours and the next wake ----

function isQuietSecond(secondOfDay, quiet) {
    const start = quiet.start * SECONDS_PER_HOUR;
    const end = quiet.end * SECONDS_PER_HOUR;
    if (start <= end) {
        return secondOfDay >= start && secondOfDay < end;
    }

    return secondOfDay >= start || secondOfDay < end;
}

// How long the frame sleeps once this page closes at `now`: one interval, stretched to the end of
// the quiet hours when it would wake inside them, as quiet_sleep_seconds (quiet_hours.cpp) does.
// The phone's time stands in for the frame's clock, which this page set when it opened.
function sleepAfterPortalSeconds(now, intervalSeconds, quiet) {
    if (!quiet) {
        return intervalSeconds;
    }

    const secondOfDay =
        now.getHours() * SECONDS_PER_HOUR + now.getMinutes() * SECONDS_PER_MINUTE + now.getSeconds();
    const wake = (secondOfDay + intervalSeconds) % SECONDS_PER_DAY;

    if (!isQuietSecond(wake, quiet)) {
        return intervalSeconds;
    }

    return intervalSeconds + ((quiet.end * SECONDS_PER_HOUR + SECONDS_PER_DAY - wake) % SECONDS_PER_DAY);
}

// Whole calendar days from one local date to another; going through UTC keeps a daylight-saving
// change from making a day 23 or 25 hours long.
function calendarDaysBetween(from, to) {
    const fromDay = Date.UTC(from.getFullYear(), from.getMonth(), from.getDate());
    const toDay = Date.UTC(to.getFullYear(), to.getMonth(), to.getDate());

    return Math.round((toDay - fromDay) / (SECONDS_PER_DAY * MILLISECONDS_PER_SECOND));
}

// Browsers load this as a plain script; Node's tests load it as a module.
if (typeof module !== 'undefined') {
    module.exports = {
        posixOffset,
        timeZoneRule,
        phoneTimeZoneRule,
        isQuietSecond,
        sleepAfterPortalSeconds,
        calendarDaysBetween,
    };
}
