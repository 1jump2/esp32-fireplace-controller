# Local web interface

The root document is rendered server-side from src/web/templates/index.html.tpl. The template renderer accepts only explicitly supplied page variables, escapes HTML text and quoted attribute values, and rejects unknown placeholders. It has no access to credentials or firmware configuration. The title and heading are rendered before JavaScript runs.

Public CSS and JavaScript assets are discovered recursively under src/web/public and served directly from flash. Templates are outside the public directory and are not served as raw files. The PlatformIO build embeds both into a generated header.

Only the API base and two client timing parameters are supplied as HTML data attributes. Token length hints are rendered as input attributes; server-side authentication remains authoritative. No configuration endpoint exists. These rendered values are public, not secrets.

The token remains in page memory. Commands require explicit clicks and are never automatically retried. State polling runs while connected. Diagnostics are loaded on demand. HTTP is plaintext; use only on an isolated trusted network. Provisioning, compilation, browser and hardware validation remain outstanding.

Language selection is stored in Config::webLanguage (Preferences key web_language). English is the configuration default. The build discovers private JSON catalogues by filename and validates all required template keys; the locale identifier is derived from the filename. Unknown configured locales fail configuration validation. The web server resolves the configured locale without referencing individual catalogues. Adding a language requires a complete JSON catalogue and rebuilding firmware, not changing the renderer or registry. JavaScript consumes only translated display strings rendered into an inert HTML template element. It never fetches a catalogue or configuration endpoint. Command and state identifiers remain unchanged on the wire. Diagnostic JSON is intentionally raw. Translation interpolation uses textContent, never HTML injection. All required strings are validated by the existing build-time template coverage check.
