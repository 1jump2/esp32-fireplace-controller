<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{{device_name}}</title>
<link rel="stylesheet" href="/assets/css/style.css">
</head>
<body>
<header><h1 id="device-name">{{device_name}}</h1><p id="connection" role="status">Disconnected</p></header>
<main data-api-base="{{api_base}}" data-poll-ms="{{poll_ms}}" data-request-timeout-ms="{{request_timeout_ms}}">
<noscript>JavaScript is required to use this interface.</noscript>
<section>
<h2>Access</h2>
<form id="access">
<label for="token">API access token</label>
<input id="token" type="password" autocomplete="off" required minlength="{{min_token_length}}" maxlength="{{max_token_length}}" disabled>
<button type="submit" id="connect" disabled>Connect</button>
<button type="button" id="disconnect">Disconnect</button>
</form>
<small>Use only on a trusted isolated network. This connection is not encrypted.</small>
</section>
<div id="authenticated" hidden>
<section>
<h2>Appliance state</h2>
<dl id="state-values"></dl>
<small>Radio transmission is not confirmation of appliance operation.</small>
</section>
<section>
<h2>Controls</h2>
<div id="controls">Connect to load supported commands.</div>

</section>
<section>
<h2>Diagnostics</h2>
<button id="diagnostics" disabled>Refresh diagnostics</button>
<pre id="details"></pre>
</section>
</div>
<p id="message" role="status" aria-live="polite"></p>
</main>
<script type="module" src="/assets/js/app.js"></script>
</body>
</html>
