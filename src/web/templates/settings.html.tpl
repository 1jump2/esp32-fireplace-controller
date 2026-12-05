<form id="settings-form" autocomplete="off">
<label>{{lang.setup_name}} <input name="device_name" value="{{device_name}}" required></label>
<label>{{lang.setup_language}} <input name="locale" value="{{locale}}" required></label>
<fieldset>
<legend>{{lang.settings_wifi}}</legend>
<label>{{lang.setup_ssid}} <input name="wifi_ssid" value="{{wifi_ssid}}" required></label>
<label>{{lang.setup_password}} <input name="wifi_password" type="password" autocomplete="new-password"></label>
<label><input type="checkbox" name="clear_wifi_password" value="1">{{lang.settings_clear_wifi}}</label>
</fieldset>
<fieldset>
<legend>{{lang.settings_mqtt}}</legend>
<label>{{lang.settings_mqtt_host}} <input name="mqtt_host" value="{{mqtt_host}}"></label>
<label>{{lang.settings_mqtt_port}} <input name="mqtt_port" type="number" value="{{mqtt_port}}" required></label>
<label>{{lang.settings_mqtt_prefix}} <input name="mqtt_prefix" value="{{mqtt_prefix}}" required></label>
<label>{{lang.settings_mqtt_username}} <input name="mqtt_username" value="{{mqtt_username}}"></label>
<label>{{lang.settings_mqtt_password}} <input name="mqtt_password" type="password" autocomplete="new-password"></label>
<label><input type="checkbox" name="clear_mqtt_password" value="1">{{lang.settings_clear_mqtt}}</label>
<p>{{lang.settings_mqtt_warning}}</p>
</fieldset>
<fieldset>
<legend>{{lang.access}}</legend>
<label>{{lang.settings_new_token}} <input name="http_token" type="password" autocomplete="new-password" minlength="{{min_token_length}}" maxlength="{{max_token_length}}"></label>
</fieldset>
<p>{{lang.settings_secret_hint}}</p>
<p>{{lang.settings_network_warning}}</p>
<button type="submit">{{lang.settings_save}}</button>
</form>
<p>{{lang.settings_restart}}</p>
