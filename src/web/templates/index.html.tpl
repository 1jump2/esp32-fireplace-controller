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
<input id="token" value="{{access_token}}" type="password" autocomplete="off" required minlength="{{min_token_length}}" maxlength="{{max_token_length}}" disabled>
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
<h2>{{lang.rf_title}}</h2>
<p>{{lang.rf_instructions}}</p>
<button type="button" id="rf-start" disabled>{{lang.rf_start}}</button>
<button type="button" id="rf-refresh" disabled>{{lang.rf_refresh}}</button>
<button type="button" id="rf-replay" disabled>{{lang.rf_replay}}</button>
<p id="rf-status" role="status" aria-live="polite">{{lang.rf_empty}}</p>
<pre id="rf-details"></pre>
</section>
<section>
<h2>{{lang.diagnostics}}</h2>
<button id="diagnostics" disabled>{{lang.refresh_diagnostics}}</button>
<pre id="details"></pre>
</section>
</div>
<section id="settings-section" hidden>
<h2>{{lang.settings_title}}</h2>
<button id="settings-load" type="button">{{lang.settings_load}}</button>
<div id="settings-content"></div>
</section>
<p id="message" role="status" aria-live="polite"></p>
</main>
<template id="interface-messages">
<span data-key="settings_saved">{{lang.settings_saved}}</span>
<span data-key="settings_invalid">{{lang.settings_invalid}}</span>
<span data-key="disconnected">{{lang.disconnected}}</span>
<span data-key="connecting">{{lang.connecting}}</span>
<span data-key="connected">{{lang.connected}}</span>
<span data-key="invalid_interface">{{lang.invalid_interface}}</span>
<span data-key="request_rejected">{{lang.request_rejected}}</span>
<span data-key="request_failed">{{lang.request_failed}}</span>
<span data-key="invalid_state">{{lang.invalid_state}}</span>
<span data-key="invalid_capabilities">{{lang.invalid_capabilities}}</span>
<span data-key="unconfirmed_response">{{lang.unconfirmed_response}}</span>
<span data-key="command_transmitted">{{lang.command_transmitted}}</span>
<span data-key="command_uncertain">{{lang.command_uncertain}}</span>
<span data-key="state_state">{{lang.state_state}}</span>
<span data-key="state_requested">{{lang.state_requested}}</span>
<span data-key="state_transmitted">{{lang.state_transmitted}}</span>
<span data-key="state_heating">{{lang.state_heating}}</span>
<span data-key="state_unknown">{{lang.state_unknown}}</span>
<span data-key="state_on">{{lang.state_on}}</span>
<span data-key="state_off">{{lang.state_off}}</span>
<span data-key="command_on">{{lang.command_on}}</span>
<span data-key="command_off">{{lang.command_off}}</span>
<span data-key="command_flame">{{lang.command_flame}}</span>
<span data-key="command_sound">{{lang.command_sound}}</span>
<span data-key="command_left">{{lang.command_left}}</span>
<span data-key="command_right">{{lang.command_right}}</span>
<span data-key="command_plus">{{lang.command_plus}}</span>
<span data-key="command_minus">{{lang.command_minus}}</span>
<span data-key="unknown_field">{{lang.unknown_field}}</span>
<span data-key="unknown_value">{{lang.unknown_value}}</span>
<span data-key="unknown_command">{{lang.unknown_command}}</span>
<span data-key="reconnecting">{{lang.reconnecting}}</span>
<span data-key="rf_title">{{lang.rf_title}}</span>
<span data-key="rf_instructions">{{lang.rf_instructions}}</span>
<span data-key="rf_start">{{lang.rf_start}}</span>
<span data-key="rf_refresh">{{lang.rf_refresh}}</span>
<span data-key="rf_replay">{{lang.rf_replay}}</span>
<span data-key="rf_empty">{{lang.rf_empty}}</span>
<span data-key="rf_armed">{{lang.rf_armed}}</span>
<span data-key="rf_receiving">{{lang.rf_receiving}}</span>
<span data-key="rf_complete">{{lang.rf_complete}}</span>
<span data-key="rf_timeout">{{lang.rf_timeout}}</span>
<span data-key="rf_overflow">{{lang.rf_overflow}}</span>
<span data-key="rf_limit">{{lang.rf_limit}}</span>
<span data-key="rf_failed">{{lang.rf_failed}}</span>
<span data-key="rf_unknown">{{lang.rf_unknown}}</span>
<span data-key="rf_confirm">{{lang.rf_confirm}}</span>
<span data-key="rf_sent">{{lang.rf_sent}}</span>
<span data-key="rf_uncertain">{{lang.rf_uncertain}}</span>
<span data-key="rf_invalid">{{lang.rf_invalid}}</span>
</template>
<script type="module" src="/assets/js/app.js"></script>
</body>
</html>
