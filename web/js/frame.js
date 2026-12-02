// The Frame tab: the status tiles, Details, the frame's clock, the interval and the quiet hours.

const infoTab = document.querySelector('.tab[data-view="view-info"]');
const statusTiles = document.getElementById('status');
const statusDetails = document.getElementById('status-details');
const problemBanner = document.getElementById('problem');
const intervalButtons = document.querySelectorAll('#interval button');
const quietButtons = document.querySelectorAll('#quiet button');
const quietStart = document.getElementById('quiet-start');
const quietEnd = document.getElementById('quiet-end');
const quietHours = document.getElementById('quiet-hours');
const schedule = document.getElementById('schedule');

function describeInterval(seconds) {
    if (seconds % SECONDS_PER_DAY === 0) {
        const days = seconds / SECONDS_PER_DAY;
        if (days === 1) {
            return 'every day';
        }

        return 'every ' + days + ' days';
    }
    if (seconds % SECONDS_PER_HOUR === 0) {
        return 'every ' + seconds / SECONDS_PER_HOUR + ' h';
    }

    return 'every ' + Math.round(seconds / SECONDS_PER_MINUTE) + ' min';
}

function describeCount(count) {
    if (count === 1) {
        return '1 photo';
    }

    return count + ' photos';
}

// Above this the battery reads Full, below it Half; Low is the frame's own low-battery hold.
const BATTERY_FULL_PERCENT = 70;

const PERCENT_PER_WHOLE = 100;

const MILLIVOLTS_PER_VOLT = 1000;

const BYTES_PER_GIGABYTE = 1e9;

// A clock that was off by less than this many units is described in the next smaller unit.
const DRIFT_UNIT_LIMIT = 2;

// What setting the frame's clock found, for Details; empty until it answered.
let clockResult = '';

function describeFreeSpace(bytes) {
    if (bytes === null) {
        return 'unknown';
    }

    return (bytes / BYTES_PER_GIGABYTE).toFixed(1) + ' GB';
}

// The frame sends a null percentage without a battery (USB power only), and holds its refreshes
// while the battery is low.
function batteryLevel(percent, hold) {
    if (percent === null) {
        return { name: 'USB', fill: 1, detail: 'no battery' };
    }

    const fill = percent / PERCENT_PER_WHOLE;
    const detail = percent + '%';
    if (hold) {
        return { name: 'Low', fill, detail };
    }
    if (percent >= BATTERY_FULL_PERCENT) {
        return { name: 'Full', fill, detail };
    }

    return { name: 'Half', fill, detail };
}

// A bar under the battery level; red when the battery is low (css/frame.css).
function batteryMeter(battery) {
    const level = document.createElement('i');
    level.style.width = battery.fill * PERCENT_PER_WHOLE + '%';

    const meter = document.createElement('span');
    meter.className = 'meter battery-' + battery.name.toLowerCase();
    meter.append(level);

    return meter;
}

function statTile(label, value, detail) {
    const name = document.createElement('span');
    name.className = 'stat-label';
    name.textContent = label;

    const amount = document.createElement('span');
    amount.className = 'stat-value';
    amount.append(value);

    const tile = document.createElement('div');
    tile.className = 'stat';
    tile.append(name, amount);

    if (detail) {
        const note = document.createElement('span');
        note.className = 'stat-detail';
        note.textContent = detail;
        tile.append(note);
    }

    return tile;
}

// The Details facts as [name, value] rows; the clock, the frame time, quiet hours and the network
// only when known.
function describeDetails(info) {
    const rows = [
        ['Battery', (info.battery_mv / MILLIVOLTS_PER_VOLT).toFixed(2) + ' V'],
        ['Card', describeFreeSpace(info.sd_free_bytes) + ' free · ' + info.count + ' of ' + info.max +
            ' photos'],
    ];

    if (clockResult !== '') {
        rows.push(['Clock', clockResult]);
    }

    // UTC like the serial log; 'en-GB' gives 24-hour time whatever the phone's language.
    if (info.rtc_epoch !== null && info.rtc_epoch !== undefined) {
        const time = new Date(info.rtc_epoch * MILLISECONDS_PER_SECOND);
        rows.push(['Frame time', time.toLocaleTimeString('en-GB', { timeZone: 'UTC' }) + ' UTC']);
    }

    if (info.quiet) {
        const quiet = info.quiet;
        rows.push(['Quiet hours', hourText(quiet.start) + '–' + hourText(quiet.end) + ', ' + quiet.rule]);
    }

    let network = location.host;
    if (info.network) {
        network = info.network + ' · ' + location.host;
    }
    rows.push(['Network', network]);

    return rows;
}

function showDetails(info) {
    statusDetails.replaceChildren();

    for (const [name, value] of describeDetails(info)) {
        const term = document.createElement('dt');
        term.textContent = name;

        const detail = document.createElement('dd');
        detail.textContent = value;
        statusDetails.append(term, detail);
    }
}

// "3 s", "5 min" or "4 h": how far the frame's clock was off.
function describeDrift(seconds) {
    if (seconds < DRIFT_UNIT_LIMIT * SECONDS_PER_MINUTE) {
        return seconds + ' s';
    }
    if (seconds < DRIFT_UNIT_LIMIT * SECONDS_PER_HOUR) {
        return Math.round(seconds / SECONDS_PER_MINUTE) + ' min';
    }

    return Math.round(seconds / SECONDS_PER_HOUR) + ' h';
}

// The frame's answer to POST /api/time: whether its clock was set, whether it had lost its time
// (likely a flat coin cell) and how far it was off (the clock minus the phone, so negative is behind).
function describeClock(answer) {
    if (answer.was_lost) {
        return 'Set (had stopped: check the coin cell)';
    }
    if (!answer.was_set) {
        return 'Set (was unset)';
    }
    if (answer.offset_seconds === 0) {
        return 'Set (equal)';
    }

    const drift = describeDrift(Math.abs(answer.offset_seconds));
    if (answer.offset_seconds < 0) {
        return 'Set (' + drift + ' behind)';
    }

    return 'Set (' + drift + ' ahead)';
}

// Sent when the page opens, before the list, so each portal open sets the clock; its drift shows
// in Details once the status is in. A failure leaves the clock as it was.
async function setFrameClock() {
    const seconds = Math.floor(Date.now() / MILLISECONDS_PER_SECOND);

    try {
        const response = await fetch('/api/time', { method: 'POST', body: String(seconds) });
        if (!response.ok) {
            clockResult = 'Not set (' + response.status + ')';
            return;
        }

        clockResult = describeClock(await response.json());
    } catch (error) {
        clockResult = 'Not set (' + error.message + ')';
    }
}

function showStatus(info) {
    frameStatus = info;
    nextId = info.next;

    const battery = batteryLevel(info.battery_percent, info.battery_hold);

    collectionCount.textContent = describeCount(info.count);

    const batteryTile = statTile('Battery', battery.name, battery.detail);
    batteryTile.append(batteryMeter(battery));

    statusTiles.replaceChildren(
        batteryTile,
        statTile('This round', info.shown + ' of ' + info.count, 'photos shown')
    );

    showDetails(info);
    markInterval(info.interval_seconds);
    markQuietHours(info.quiet);

    const hasProblem = info.last_problem !== null;
    problemBanner.hidden = !hasProblem;
    problemBanner.textContent = 'Last problem: ' + info.last_problem;

    // A low battery also puts the dot on the Frame tab, now that the header no longer shows it.
    infoTab.classList.toggle('alert', hasProblem || battery.name === 'Low');
}

const HOURS_PER_DAY = 24;

// The quiet hours the dropdowns offer before any were saved.
const DEFAULT_QUIET_START = 22;

const DEFAULT_QUIET_END = 6;

// The hours the dropdowns show while quiet hours are off, so turning them on starts from these.
let quietPick = { start: DEFAULT_QUIET_START, end: DEFAULT_QUIET_END };

// Selects the button of the frame's interval; none when the card holds another value.
function markInterval(seconds) {
    for (const button of intervalButtons) {
        button.classList.toggle('selected', Number(button.dataset.seconds) === seconds);
        button.disabled = false;
    }
}

// Saves the picked interval on the frame; the sleep after this portal already uses it. The
// status is not asked for again (counting the free space is slow), only redrawn.
async function setFrameInterval(seconds) {
    for (const button of intervalButtons) {
        button.disabled = true;
    }

    const request = { method: 'POST', body: String(seconds) };
    if (await sendSetting('/api/interval', request, 'interval')) {
        frameStatus.interval_seconds = seconds;
        showToast('A new photo ' + describeInterval(seconds));
    }

    showStatus(frameStatus);
}

// "07:00" for an hour.
function hourText(hour) {
    return String(hour).padStart(2, '0') + ':00';
}

// What the interval and quiet hours add up to, like "A new photo every 6 h, none from 22:00 to
// 06:00." The frame counts the interval from its last wake, so no clock times are promised.
function describeSchedule(intervalSeconds, quiet) {
    const every = 'A new photo ' + describeInterval(intervalSeconds);
    if (!quiet) {
        return every + ', day and night.';
    }

    return every + ', none from ' + hourText(quiet.start) + ' to ' + hourText(quiet.end) + '.';
}

// Shows the frame's quiet hours: Off or On, the hours in the dropdowns (hidden while off) and the
// schedule they give with the interval.
function markQuietHours(quiet) {
    if (quiet) {
        quietPick = { start: quiet.start, end: quiet.end };
    }

    for (const button of quietButtons) {
        button.classList.toggle('selected', (button.dataset.on === 'yes') === Boolean(quiet));
        button.disabled = false;
    }

    quietStart.value = quietPick.start;
    quietEnd.value = quietPick.end;

    quietStart.disabled = false;
    quietEnd.disabled = false;

    quietHours.hidden = !quiet;
    schedule.textContent = describeSchedule(frameStatus.interval_seconds, quiet);
}

// Saves quiet hours with this phone's time-zone rule (local_time.js), so the frame can tell its
// UTC clock's local hour, or turns them off (null). The sleep after this portal already uses them.
async function setQuietHours(hours) {
    for (const control of [...quietButtons, quietStart, quietEnd]) {
        control.disabled = true;
    }

    let body = 'off';
    let quiet = null;
    if (hours) {
        const rule = phoneTimeZoneRule();
        body = hours.start + ' ' + hours.end + ' ' + rule;
        quiet = { start: hours.start, end: hours.end, rule };
    }

    if (await sendSetting('/api/quiet', { method: 'POST', body }, 'quiet hours')) {
        frameStatus.quiet = quiet;
        showToast(describeQuietHours(quiet));
    }

    showStatus(frameStatus);
}

// A new hour in a dropdown saves at once; equal hours would mean none, so they are refused.
function pickQuietHours() {
    const hours = { start: Number(quietStart.value), end: Number(quietEnd.value) };
    if (hours.start === hours.end) {
        showToast('Pick two different hours');
        showStatus(frameStatus);
        return;
    }

    setQuietHours(hours);
}

function describeQuietHours(quiet) {
    if (!quiet) {
        return 'Quiet hours off';
    }

    return 'No new photos from ' + hourText(quiet.start) + ' until ' + hourText(quiet.end);
}

for (const button of intervalButtons) {
    button.addEventListener('click', () => setFrameInterval(Number(button.dataset.seconds)));
}

for (let hour = 0; hour < HOURS_PER_DAY; ++hour) {
    quietStart.add(new Option(hourText(hour), hour));
    quietEnd.add(new Option(hourText(hour), hour));
}

for (const button of quietButtons) {
    button.addEventListener('click', () => {
        if (button.dataset.on === 'yes') {
            setQuietHours(quietPick);
        } else {
            setQuietHours(null);
        }
    });
}

quietStart.addEventListener('change', pickQuietHours);

quietEnd.addEventListener('change', pickQuietHours);
