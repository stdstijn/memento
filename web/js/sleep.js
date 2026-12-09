// Letting the frame sleep: the sleep sheet, and the exit screen shown once the session has ended.

const sleepSheet = document.getElementById('sleep-sheet');
const sleepText = document.getElementById('sleep-text');
const finishButton = document.getElementById('finish');
const finishedScreen = document.getElementById('finished');
const finishedPicture = document.getElementById('finished-picture');
const finishedTitle = document.getElementById('finished-title');
const finishedText = document.getElementById('finished-text');
const finishedWait = document.getElementById('finished-wait');

// Ends the portal so the frame sleeps now. The frame turns Wi-Fi off right after it answers, so a
// lost connection counts as finished too; only an error answer keeps the app open.
async function finishSession() {
    finishButton.disabled = true;

    // Closed first, because the toast and the exit screen are drawn under an open dialog.
    sleepSheet.close();

    try {
        const response = await fetch('/api/finish', { method: 'POST' });
        if (!response.ok) {
            showToast('The frame did not finish (' + response.status + ')');
            finishButton.disabled = false;
            return;
        }
    } catch {
        // Expected when Wi-Fi went off before the answer arrived.
    }

    // The photo on the frame, copied from the top of the gallery; left out when there is none.
    finishedPicture.hidden = onFrame.hidden;
    finishedWait.hidden = true;

    let title = 'Sleeping now';
    const next = describeNextPhoto();
    if (next !== '' && nextId !== null) {
        title = 'Your pick comes ' + next;
    } else if (next !== '') {
        title = 'Next photo ' + next;
    }

    showFinishedScreen(
        onFramePicture,
        title,
        "Hold the frame's button until its light turns blue (about 5 seconds) to come back here."
    );
}

// "at 06:00", "tomorrow at 06:00" or "on Friday at 06:00": the clock time the frame wakes at.
function describeWakeTime(now, wake) {
    const clock = hourText(wake.getHours());
    const days = calendarDaysBetween(now, wake);

    if (days === 0) {
        return 'at ' + clock;
    }
    if (days === 1) {
        return 'tomorrow at ' + clock;
    }

    return 'on ' + wake.toLocaleDateString('en-GB', { weekday: 'long' }) + ' at ' + clock;
}

// "in about 6 hours".
function describeWakeIn(seconds) {
    const hours = Math.round(seconds / SECONDS_PER_HOUR);
    if (hours === 1) {
        return 'in about 1 hour';
    }

    return 'in about ' + hours + ' hours';
}

// When the next photo comes if this page closes now: "in about 6 hours", or the end of the quiet
// hours as a clock time ("tomorrow at 06:00"); empty before the status is in.
function describeNextPhoto() {
    if (!frameStatus) {
        return '';
    }

    const now = new Date();
    const seconds = sleepAfterPortalSeconds(now, frameStatus.interval_seconds, frameStatus.quiet);

    if (seconds === frameStatus.interval_seconds) {
        return describeWakeIn(seconds);
    }

    return describeWakeTime(now, new Date(now.getTime() + seconds * MILLISECONDS_PER_SECOND));
}

// Which photo stays on the frame: its caption when it has one.
function describeKeptPhoto() {
    const caption = captions.get(onFrame.dataset.id);
    if (!onFrame.hidden && caption) {
        return 'It keeps showing “' + caption + '”.';
    }

    return 'It keeps showing the photo it shows now.';
}

// Which photo comes next: the photo picked with Show next, by its caption when it has one.
function describeComingPhoto() {
    if (nextId === null) {
        return 'The next photo';
    }

    const caption = captions.get(nextId);
    if (caption) {
        return 'Your pick, “' + caption + '”,';
    }

    return 'Your pick';
}

// Says which photo stays on the frame and when the next one comes.
function openSleepSheet() {
    let text = describeKeptPhoto();
    const next = describeNextPhoto();

    if (next !== '') {
        text += ' ' + describeComingPhoto() + ' comes ' + next + '.';
    }

    sleepText.textContent = text;
    finishButton.disabled = false;
    sleepSheet.showModal();
}

// The last screen once the session has ended, with a copy of the picture the frame shows.
function showFinishedScreen(picture, title, text) {
    clearPictureQueue();

    if (picture.classList.contains('empty')) {
        drawPicture(finishedPicture, null);
    } else {
        drawPicture(finishedPicture, picture);
    }

    finishedTitle.textContent = title;
    finishedText.textContent = text;
    finishedScreen.hidden = false;

    for (const part of document.querySelectorAll('header, main, nav')) {
        part.hidden = true;
    }
}

finishButton.addEventListener('click', finishSession);

document.getElementById('sleep-open').addEventListener('click', openSleepSheet);

document.getElementById('sleep-cancel').addEventListener('click', () => sleepSheet.close());

sleepSheet.addEventListener('click', (event) => {
    if (event.target === sleepSheet) {
        sleepSheet.close();
    }
});
