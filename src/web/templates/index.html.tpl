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
<button type="button" id="refresh-state" disabled>{{lang.refresh_state}}</button>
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
<div id="library-editor">
<label for="library-slot">{{lang.library_assign}}</label>
<div class="rf-actions">
<select id="library-slot" disabled></select>
<select id="library-child" aria-label="{{lang.library_target}}" disabled></select>
</div>
<div id="library-child-name-row" hidden>
<label for="library-child-name">{{lang.library_child_name}}</label>
<input id="library-child-name" type="text" maxlength="64" autocomplete="off" disabled>
</div>
<button type="button" id="library-save" disabled>{{lang.library_save}}</button>
<p id="library-assign-status" role="status" aria-live="polite"></p>
</div>
<details><summary>{{lang.library_pulses}}</summary><pre id="rf-details"></pre></details>
<details>
<summary>{{lang.rf_config}}</summary>
<p>{{lang.rf_config_hint}}</p>
<form id="rf-config">
<fieldset id="rf-config-fields" disabled>
<div class="rf-actions">
<button type="button" id="rf-defaults">{{lang.rf_defaults}}</button>
<button type="button" id="rf-diagnostic">{{lang.rf_diagnostic}}</button>
</div>
<label for="rf-frequency_mhz">{{lang.rf_field_frequency_mhz}}</label><input id="rf-frequency_mhz" name="frequency_mhz" type="number" step="any" required>
<label for="rf-datarate_kbaud">{{lang.rf_field_datarate_kbaud}}</label><input id="rf-datarate_kbaud" name="datarate_kbaud" type="number" step="any" required>
<label for="rf-rx_bw_khz">{{lang.rf_field_rx_bw_khz}}</label><input id="rf-rx_bw_khz" name="rx_bw_khz" type="number" step="any" required>
<label for="rf-deviation_khz">{{lang.rf_field_deviation_khz}}</label><input id="rf-deviation_khz" name="deviation_khz" type="number" step="any" required>
<label for="rf-power_dbm">{{lang.rf_field_power_dbm}}</label><input id="rf-power_dbm" name="power_dbm" type="number" step="1" required>
<label for="rf-agc2">{{lang.rf_field_agc_two}}</label><input id="rf-agc2" name="agc2" type="number" step="1" required>
<label for="rf-agc1">{{lang.rf_field_agc_one}}</label><input id="rf-agc1" name="agc1" type="number" step="1" required>
<label for="rf-agc0">{{lang.rf_field_agc_zero}}</label><input id="rf-agc0" name="agc0" type="number" step="1" required>
<label for="rf-wait_ms">{{lang.rf_field_wait_ms}}</label><input id="rf-wait_ms" name="wait_ms" type="number" step="1" required>
<label for="rf-duration_ms">{{lang.rf_field_duration_ms}}</label><input id="rf-duration_ms" name="duration_ms" type="number" step="1" required>
<label for="rf-quiet_ms">{{lang.rf_field_quiet_ms}}</label><input id="rf-quiet_ms" name="quiet_ms" type="number" step="1" required>
<label for="rf-threshold_dbm">{{lang.rf_field_threshold_dbm}}</label><input id="rf-threshold_dbm" name="threshold_dbm" type="number" step="1" required>
<label for="rf-pulse_limit">{{lang.rf_field_pulse_limit}}</label><input id="rf-pulse_limit" name="pulse_limit" type="number" step="1" required>
<label for="rf-auto_threshold">{{lang.rf_field_auto_threshold}}</label><input id="rf-auto_threshold" name="auto_threshold" type="checkbox">
<label for="rf-fixed_window">{{lang.rf_field_fixed_window}}</label><input id="rf-fixed_window" name="fixed_window" type="checkbox">
<button type="button" id="rf-apply">{{lang.rf_apply}}</button>
<button type="button" id="rf-save">{{lang.rf_save}}</button>
</fieldset>
</form>
</details>
</section>
<section>
<h2>{{lang.library_title}}</h2>
<p>{{lang.library_hint}}</p>
<p id="library-status" role="status" aria-live="polite"></p>
<div id="library-grid"></div>
<button type="button" id="library-add" disabled>{{lang.library_add}}</button>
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
<span data-key="rf_config">{{lang.rf_config}}</span>
<span data-key="rf_config_hint">{{lang.rf_config_hint}}</span>
<span data-key="rf_apply">{{lang.rf_apply}}</span>
<span data-key="rf_save">{{lang.rf_save}}</span>
<span data-key="rf_defaults">{{lang.rf_defaults}}</span>
<span data-key="rf_diagnostic">{{lang.rf_diagnostic}}</span>
<span data-key="rf_calibrating">{{lang.rf_calibrating}}</span>
<span data-key="rf_config_applied">{{lang.rf_config_applied}}</span>
<span data-key="rf_config_saved">{{lang.rf_config_saved}}</span>
<span data-key="rf_duration_limit">{{lang.rf_duration_limit}}</span>
<span data-key="rf_config_unavailable">{{lang.rf_config_unavailable}}</span>
<span data-key="rf_field_frequency_mhz">{{lang.rf_field_frequency_mhz}}</span>
<span data-key="rf_field_datarate_kbaud">{{lang.rf_field_datarate_kbaud}}</span>
<span data-key="rf_field_rx_bw_khz">{{lang.rf_field_rx_bw_khz}}</span>
<span data-key="rf_field_deviation_khz">{{lang.rf_field_deviation_khz}}</span>
<span data-key="rf_field_power_dbm">{{lang.rf_field_power_dbm}}</span>
<span data-key="rf_field_agc_two">{{lang.rf_field_agc_two}}</span>
<span data-key="rf_field_agc_one">{{lang.rf_field_agc_one}}</span>
<span data-key="rf_field_agc_zero">{{lang.rf_field_agc_zero}}</span>
<span data-key="rf_field_wait_ms">{{lang.rf_field_wait_ms}}</span>
<span data-key="rf_field_duration_ms">{{lang.rf_field_duration_ms}}</span>
<span data-key="rf_field_quiet_ms">{{lang.rf_field_quiet_ms}}</span>
<span data-key="rf_field_threshold_dbm">{{lang.rf_field_threshold_dbm}}</span>
<span data-key="rf_field_pulse_limit">{{lang.rf_field_pulse_limit}}</span>
<span data-key="rf_field_auto_threshold">{{lang.rf_field_auto_threshold}}</span>
<span data-key="rf_field_fixed_window">{{lang.rf_field_fixed_window}}</span>
<span data-key="library_title">{{lang.library_title}}</span>
<span data-key="library_hint">{{lang.library_hint}}</span>
<span data-key="library_add">{{lang.library_add}}</span>
<span data-key="library_button">{{lang.library_button}}</span>
<span data-key="library_saved">{{lang.library_saved}}</span>
<span data-key="library_empty">{{lang.library_empty}}</span>
<span data-key="library_damaged">{{lang.library_damaged}}</span>
<span data-key="library_save">{{lang.library_save}}</span>
<span data-key="library_rename">{{lang.library_rename}}</span>
<span data-key="library_clear">{{lang.library_clear}}</span>
<span data-key="library_unavailable">{{lang.library_unavailable}}</span>
<span data-key="library_saved_message">{{lang.library_saved_message}}</span>
<span data-key="library_name_prompt">{{lang.library_name_prompt}}</span>
<span data-key="library_clear_confirm">{{lang.library_clear_confirm}}</span>
<span data-key="library_replace_confirm">{{lang.library_replace_confirm}}</span>
<span data-key="library_invalid">{{lang.library_invalid}}</span>
<span data-key="library_pulses">{{lang.library_pulses}}</span>
<span data-key="library_assign">{{lang.library_assign}}</span>
<span data-key="library_choose_slot">{{lang.library_choose_slot}}</span>
<span data-key="library_target">{{lang.library_target}}</span>
<span data-key="library_direct">{{lang.library_direct}}</span>
<span data-key="library_new_child">{{lang.library_new_child}}</span>
<span data-key="library_child_name">{{lang.library_child_name}}</span>
<span data-key="library_child_number">{{lang.library_child_number}}</span>
<span data-key="library_child_saved_message">{{lang.library_child_saved_message}}</span>
<span data-key="library_child_name_prompt">{{lang.library_child_name_prompt}}</span>
<span data-key="library_child_clear_confirm">{{lang.library_child_clear_confirm}}</span>
<span data-key="library_child_replace_confirm">{{lang.library_child_replace_confirm}}</span>
<span data-key="connection_interrupted">{{lang.connection_interrupted}}</span>
<span data-key="rf_status_uncertain">{{lang.rf_status_uncertain}}</span>
</template>
<script type="module" src="/assets/js/app.js"></script>
</body>
</html>
