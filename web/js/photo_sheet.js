// The photo sheet: the picture, its caption, Show now, Show next and Delete.

const sheet = document.getElementById('photo-sheet');
const sheetPicture = document.getElementById('sheet-picture');
const sheetCaption = document.getElementById('sheet-caption');
const sheetCaptionText = document.getElementById('sheet-caption-text');
const sheetCaptionField = document.getElementById('sheet-caption-field');
const sheetCaptionNote = document.getElementById('sheet-caption-note');
const sheetCurrent = document.getElementById('sheet-current');
const sheetAdded = document.getElementById('sheet-added');
const sheetActions = document.getElementById('sheet-actions');
const sheetConfirm = document.getElementById('sheet-confirm');
const sheetNext = document.getElementById('sheet-next');
const sheetShowRow = document.getElementById('sheet-show-row');
const sheetShow = document.getElementById('sheet-show');
const sheetShowConfirm = document.getElementById('sheet-show-confirm');
const sheetShowQuestion = document.getElementById('sheet-show-question');

// The photo the sheet shows.
let sheetId = null;

// Set by Escape, so leaving the caption field does not save.
let captionEditCancelled = false;

// The thumbnail is copied from the gallery tile at once; the preview follows (showPreview).
function openSheet(item) {
    sheetId = item.dataset.id;
    sheetAdded.textContent = describeAddedOrName(sheetId);

    showSheetCaption(sheetId);

    const isCurrent = item.classList.contains('current');
    const isNext = sheetId === nextId;

    // "Photo 3 of 12", with the photo's state when it has one.
    const position = Array.from(list.children).indexOf(item) + 1;
    let kicker = 'Photo ' + position + ' of ' + list.children.length;

    if (isCurrent) {
        kicker += ' · On the frame now';
    } else if (isNext) {
        kicker += ' · Shows next';
    }

    sheetCurrent.textContent = kicker;

    // The photo on the frame needs no pick and showing it again would only redraw it; a picked
    // one offers to undo the pick.
    sheetShowRow.hidden = isCurrent;

    sheetNext.disabled = false;
    if (isNext) {
        sheetNext.textContent = "Don't show next";
    } else {
        sheetNext.textContent = 'Show next';
    }

    sheetActions.hidden = false;
    sheetConfirm.hidden = true;
    sheetShowConfirm.hidden = true;

    drawPicture(sheetPicture, item.querySelector('.thumbnail'));

    sheet.showModal();
    showPreview(sheetId);
}

// Draws the preview over the thumbnail, if the sheet still shows that photo.
async function showPreview(id) {
    const preview = await loadPreview(id);
    if (preview && sheet.open && sheetId === id) {
        drawPicture(sheetPicture, preview);
    }
}

// Picks the sheet's photo to come next, or undoes that pick. The sheet closes first, because the
// toast is drawn under the open dialog.
async function toggleNext() {
    const id = sheetId;
    const picking = id !== nextId;

    sheetNext.disabled = true;
    sheet.close();

    let request = { method: 'DELETE' };
    if (picking) {
        request = { method: 'POST', body: id };
    }
    if (!(await sendSetting('/api/next', request, 'next photo'))) {
        return;
    }

    if (picking) {
        nextId = id;
        showToast("Shows next: hold the frame's button until its light turns green, or wait for the timer");
    } else {
        nextId = null;
        showToast('Back to the shuffle');
    }

    // Without a status the page never loaded one, but the pick itself still went through.
    if (frameStatus) {
        frameStatus.next = nextId;
    }

    markNext();
}

// Show now ends the portal, so it asks first; it also says when it replaces another photo's pick.
function askShowNow() {
    let question = 'Show it now? The frame changes in about 30 seconds and this page closes.';

    if (nextId !== null && nextId !== sheetId) {
        question += ' It replaces the photo picked to show next.';
    }

    sheetShowQuestion.textContent = question;
    sheetActions.hidden = true;
    sheetShowConfirm.hidden = false;
}

// The frame saves the photo as the next pick and ends the session, then shows it before it
// sleeps. A lost connection counts as done, as after Done.
async function showNow() {
    const id = sheetId;

    sheetShowConfirm.hidden = true;

    try {
        const response = await fetch('/api/show', { method: 'POST', body: id });
        if (!response.ok) {
            sheetActions.hidden = false;
            showToast('The photo could not be shown (' + response.status + ')');
            return;
        }
    } catch {
        // Expected when Wi-Fi went off before the answer arrived.
    }

    sheet.close();

    finishedPicture.hidden = false;
    finishedWait.hidden = false;

    showFinishedScreen(
        sheetPicture,
        'Changing to this photo',
        'About 30 seconds, then the frame sleeps. Hold its button until its light turns blue ' +
            '(about 5 seconds) to come back here.'
    );
}

// The caption line: the caption with its pencil, or "Add a caption". Hidden until the caption is
// loaded, so an existing one is never shown as missing and overwritten.
async function showSheetCaption(id) {
    sheetCaption.hidden = true;
    sheetCaptionField.hidden = true;

    sheetCaptionNote.textContent = '';
    sheetCaptionNote.classList.remove('over');

    try {
        await loadCaption(id);
    } catch {
        if (sheetId === id) {
            sheetCaptionNote.textContent = 'Caption could not be loaded';
        }
        return;
    }

    if (sheetId !== id) {
        return;
    }

    const caption = captions.get(id);
    sheetCaption.classList.toggle('empty', caption === '');

    if (caption === '') {
        sheetCaptionText.textContent = 'Add a caption';
    } else {
        sheetCaptionText.textContent = caption;
    }

    sheetCaption.hidden = false;
}

// The field is as tall as its text, so a long caption takes a second line. Set here because
// Safari does not support CSS field-sizing.
function fitCaptionField() {
    sheetCaptionField.style.height = 'auto';
    sheetCaptionField.style.height = sheetCaptionField.scrollHeight + 'px';
}

function startCaptionEdit() {
    captionEditCancelled = false;

    sheetCaptionField.value = captions.get(sheetId);
    sheetCaptionField.hidden = false;
    sheetCaption.hidden = true;

    fitCaptionField();

    showCaptionCount(sheetCaptionNote, sheetCaptionField.value);

    sheetCaptionField.focus();
    sheetCaptionField.select();
}

// Leaving the field saves, unless Escape cancelled or nothing changed. Also runs when the sheet
// closes while editing.
async function finishCaptionEdit() {
    const id = sheetId;
    const caption = cleanCaption(sheetCaptionField.value);
    const unchanged = caption === captions.get(id);

    if (captionEditCancelled || unchanged) {
        showSheetCaption(id);
        return;
    }
    if (captionBytes(caption) > CAPTION_MAX_BYTES) {
        await showSheetCaption(id);
        sheetCaptionNote.textContent = 'Not saved: too long';
        return;
    }

    sheetCaptionField.hidden = true;
    sheetCaptionNote.textContent = 'Saving…';

    const problem = await saveCaption(id, caption);

    if (problem === null) {
        showFrameNameIfCurrent(id);
    }

    await showSheetCaption(id);

    if (problem && sheetId === id) {
        sheetCaptionNote.textContent = 'Not saved (' + problem + ')';
    }
}

async function confirmDelete() {
    sheet.close();
    await deletePhoto(sheetId);
}

async function deletePhoto(id) {
    try {
        const response = await fetch('/api/images/' + id, { method: 'DELETE' });
        const text = await response.text();

        if (response.ok) {
            showToast('Photo deleted');
        } else {
            showToast('Delete failed: ' + text);
        }
    } catch (error) {
        showToast('Delete failed: ' + error.message);
    }

    await load();
}

sheetNext.addEventListener('click', toggleNext);

sheetCaption.addEventListener('click', startCaptionEdit);

sheetCaptionField.addEventListener('input', () => {
    fitCaptionField();
    showCaptionCount(sheetCaptionNote, cleanCaption(sheetCaptionField.value));
});

// Enter saves (a caption is one line); Escape cancels without also closing the sheet.
sheetCaptionField.addEventListener('keydown', (event) => {
    if (event.key === 'Enter') {
        event.preventDefault();
        sheetCaptionField.blur();
    }
    if (event.key === 'Escape') {
        event.preventDefault();
        captionEditCancelled = true;
        sheetCaptionField.blur();
    }
});

sheetCaptionField.addEventListener('blur', finishCaptionEdit);

document.getElementById('sheet-delete').addEventListener('click', () => {
    sheetActions.hidden = true;
    sheetConfirm.hidden = false;
});

document.getElementById('sheet-cancel').addEventListener('click', () => sheet.close());

sheetShow.addEventListener('click', askShowNow);

document.getElementById('sheet-show-go').addEventListener('click', showNow);

document.getElementById('sheet-show-cancel').addEventListener('click', () => {
    sheetShowConfirm.hidden = true;
    sheetActions.hidden = false;
});

document.getElementById('sheet-confirm-delete').addEventListener('click', confirmDelete);

document.getElementById('sheet-close').addEventListener('click', () => sheet.close());

// A tap on the dimmed backdrop lands on the dialog itself and closes the sheet.
sheet.addEventListener('click', (event) => {
    if (event.target === sheet) {
        sheet.close();
    }
});
