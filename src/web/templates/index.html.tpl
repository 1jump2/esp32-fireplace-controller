<!doctype html>
<html lang="{{lang.locale}}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{{device_name}}</title>
<link rel="stylesheet" href="/assets/css/style.css">
</head>
<body>
<header><h1 id="device-name">{{device_name}}</h1><p id="connection" role="status">{{lang.disconnected}}</p></header>
<main data-api-base="{{api_base}}" data-poll-ms="{{poll_ms}}" data-request-timeout-ms="{{request_timeout_ms}}">
<noscript>{{lang.javascript_required}}</noscript>
<section>
<h2>{{lang.access}}</h2>
<form id="access">
<label for="token">{{lang.access_token}}</label>
<input id="token" type="password" autocomplete="off" required minlength="{{min_token_length}}" maxlength="{{max_token_length}}" disabled>
<button type="submit" id="connect" disabled>{{lang.connect}}</button>
<button type="button" id="disconnect">{{lang.disconnect}}</button>
</form>
<small>{{lang.network_warning}}</small>
</section>
<div id="authenticated" hidden>
<section>
<h2>{{lang.appliance_state}}</h2>
<dl id="state-values"></dl>
<small>{{lang.transmission_warning}}</small>
</section>
<section>
<h2>{{lang.controls}}</h2>
<div id="controls">{{lang.connect_for_commands}}</div>

</section>
<section>
<h2>{{lang.diagnostics}}</h2>
<button id="diagnostics" disabled>{{lang.refresh_diagnostics}}</button>
<pre id="details"></pre>
</section>
</div>
<p id="message" role="status" aria-live="polite"></p>
</main>
<script type="module" src="/assets/js/app.js"></script>
</body>
</html>
