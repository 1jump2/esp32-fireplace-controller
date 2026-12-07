<!doctype html>
<html lang="{{lang.locale}}">
<head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{{lang.setup_title}}</title></head>
<body>
<h1>{{lang.setup_title}}</h1>
<p>{{lang.setup_instructions}}</p>
<form method="post" action="/">
<label>{{lang.setup_name}} <input name="device_name" value="{{device_name}}" required></label>
<label>{{lang.setup_ssid}} <input name="wifi_ssid" required></label>
<label>{{lang.setup_password}} <input name="wifi_password" type="password" autocomplete="off"></label>
<label>{{lang.setup_language}} <input name="locale" value="{{locale}}" required></label>
<button type="submit">{{lang.setup_submit}}</button>
</form>
</body></html>
