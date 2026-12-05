# Authenticated settings

The existing bearer-authenticated session exposes GET and POST /api/v1/settings. GET returns a server-rendered, localised HTML form containing only editable device name and locale. POST accepts application/x-www-form-urlencoded with exactly device_name and locale. It loads the stored configuration, modifies only these fields, validates using validateConfig and persists using saveConfig. No credential values are returned or changed. The browser uses the existing request/session lifecycle.

Changes are saved for the next restart; no automatic restart or RF command is triggered. The active locale remains unchanged until restart. Restart only when the appliance is safely off. Wi-Fi, MQTT, token rotation and recovery are deliberately excluded until safe connectivity change and recovery mechanisms are established. Existing NVS writes are not transactional; storage failure may leave partial changes. Compilation and browser testing remain outstanding.
