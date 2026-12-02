// Photo captions: cleaning, counting, loading and saving them. portal.js, gallery.js, photo_sheet.js
// and editor.js use them.

// The frame's caption limit (max_caption_bytes in caption_text.hpp), counted in UTF-8 bytes; the
// count shows from CAPTION_NOTICE_BYTES on.
const CAPTION_MAX_BYTES = 100;

const CAPTION_NOTICE_BYTES = 80;

// Control characters, line breaks and the Unicode line separators, which the frame rejects.
const CAPTION_BREAKS = /[\u0000-\u001F\u007F-\u009F\u2028\u2029]+/g;

// Captions loaded in this session, by photo id; an empty string is a photo without one.
const captions = new Map();

// The caption as the frame accepts it: one line without spaces at either end.
function cleanCaption(text) {
    return text.replace(CAPTION_BREAKS, ' ').trim();
}

function captionBytes(text) {
    return new TextEncoder().encode(text).length;
}

// "86 / 100" near the limit, red past it; empty otherwise.
function showCaptionCount(note, text) {
    const bytes = captionBytes(text);
    note.classList.toggle('over', bytes > CAPTION_MAX_BYTES);

    if (bytes < CAPTION_NOTICE_BYTES) {
        note.textContent = '';
        return;
    }

    note.textContent = bytes + ' / ' + CAPTION_MAX_BYTES;
}

// Resolves once the caption is in `captions` ("" when it has none); rejects when it could not be
// loaded. Asked once per session.
async function loadCaption(id) {
    if (captions.has(id)) {
        return;
    }

    const response = await fetch('/captions/' + id + '.txt');
    if (response.status === 404) {
        captions.set(id, '');
        return;
    }
    if (!response.ok) {
        throw new Error('status ' + response.status);
    }

    captions.set(id, await response.text());
}

// Saves a cleaned caption, or removes it when empty; resolves with an error text, or null when
// the frame stored it.
async function saveCaption(id, caption) {
    try {
        const response = await fetch('/api/captions/' + id, { method: 'POST', body: caption });
        if (!response.ok) {
            return response.status + ': ' + (await response.text());
        }
    } catch (error) {
        return error.message;
    }

    captions.set(id, caption);

    return null;
}
