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
<p id="message">Loading photos…</p>
<ul id="images"></ul>
<script>
const message = document.getElementById('message');
const list = document.getElementById('images');

fetch('/api/images')
  .then((response) => {
    if (!response.ok) {
      throw new Error('status ' + response.status);
    }
    return response.json();
  })
  .then((ids) => {
    message.textContent = ids.length + ' photos';
    for (const id of ids) {
      const item = document.createElement('li');
      item.textContent = id;
      list.appendChild(item);
    }
  })
  .catch((error) => {
    message.textContent = 'Photos could not be loaded (' + error.message + ').';
  });
</script>
</body>
</html>
)html";

} // namespace memento
