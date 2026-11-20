#pragma once

namespace memento
{

// The whole single page in flash; the AP has no internet, so nothing may be loaded from outside.
inline constexpr char portal_page[] = R"html(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<title>Memento</title>
</head>
<body>
<h1>Memento</h1>
<p id="status">Loading status…</p>
<p id="message">Loading photos…</p>
<ul id="images"></ul>
<h2>Add photos</h2>
<p>Pick display BMPs made by prepare_images.py; the file name becomes the photo name.</p>
<input type="file" id="picker" accept=".bmp" multiple>
<ul id="uploads"></ul>
<script>
const status = document.getElementById('status');
const message = document.getElementById('message');
const list = document.getElementById('images');
const picker = document.getElementById('picker');
const uploads = document.getElementById('uploads');

function getJson(url) {
  return fetch(url).then((response) => {
    if (!response.ok) {
      throw new Error('status ' + response.status);
    }
    return response.json();
  });
}

function describeFreeSpace(bytes) {
  if (bytes === null) {
    return 'SD free space unknown';
  }
  return (bytes / 1e9).toFixed(1) + ' GB free on the SD card';
}

function deletePhoto(id) {
  if (!confirm('Delete photo ' + id + '?')) {
    return;
  }
  fetch('/api/images/' + id, { method: 'DELETE' })
    .then((response) => response.text().then((text) => {
      if (!response.ok) {
        alert('Delete failed: ' + text);
      }
    }))
    .catch((error) => {
      alert('Delete failed: ' + error.message);
    })
    .then(load);
}

function showList(ids) {
  message.textContent = ids.length + ' photos';
  list.replaceChildren();
  for (const id of ids) {
    const item = document.createElement('li');
    const view = document.createElement('a');
    view.href = '/images/' + id + '.bmp';
    view.textContent = 'view';
    const remove = document.createElement('button');
    remove.textContent = 'delete';
    remove.addEventListener('click', () => deletePhoto(id));
    item.append(id + ' ', view, ' ', remove);
    list.appendChild(item);
  }
}

// The device serves one request at a time, so the status is asked for after the list.
function load() {
  return getJson('/api/images')
    .then(showList)
    .catch((error) => {
      message.textContent = 'Photos could not be loaded (' + error.message + ').';
    })
    .then(() => getJson('/api/status'))
    .then((info) => {
      status.textContent = info.count + ' of ' + info.max + ' photos, ' + info.shown +
        ' shown this round, battery ' + info.battery_mv + ' mV, ' +
        describeFreeSpace(info.sd_free_bytes) + '.';
    })
    .catch((error) => {
      status.textContent = 'Status could not be loaded (' + error.message + ').';
    });
}

// XMLHttpRequest instead of fetch because only it reports upload progress.
function uploadFile(file, progress, result) {
  return new Promise((resolve) => {
    const request = new XMLHttpRequest();
    request.open('POST', '/api/images');
    request.upload.addEventListener('progress', (event) => {
      if (event.lengthComputable) {
        progress.value = event.loaded / event.total;
      }
    });
    // The device checks the whole file before it answers, which takes a few seconds.
    request.upload.addEventListener('load', () => {
      result.textContent = 'checking on the device…';
    });
    request.addEventListener('load', () => {
      result.textContent = request.responseText;
      if (request.status !== 200) {
        result.textContent = 'failed (' + request.status + '): ' + request.responseText;
      }
      resolve();
    });
    request.addEventListener('error', () => {
      result.textContent = 'failed: connection lost';
      resolve();
    });
    const form = new FormData();
    form.append('file', file, file.name);
    request.send(form);
  });
}

// The device serves one request at a time, so the files go one after another.
async function uploadPicked() {
  const files = Array.from(picker.files);
  picker.disabled = true;
  uploads.replaceChildren();
  const rows = files.map((file) => {
    const item = document.createElement('li');
    const progress = document.createElement('progress');
    const result = document.createElement('span');
    result.textContent = 'waiting';
    item.append(file.name + ' ', progress, ' ', result);
    uploads.appendChild(item);
    return { progress, result };
  });
  for (let index = 0; index < files.length; ++index) {
    await uploadFile(files[index], rows[index].progress, rows[index].result);
  }
  picker.value = '';
  picker.disabled = false;
  await load();
}

picker.addEventListener('change', uploadPicked);
load();
</script>
</body>
</html>
)html";

} // namespace memento
