# HTTP API v1

All API routes except the public display-name endpoint require Authorization: Bearer <token>. The token is stored separately in credentials (http_token), minimum 32 characters. Without a configured token the API fails closed (503). Use a cryptographically random token. Provisioning remains outstanding. HTTP is plaintext; restrict to an isolated trusted network, never expose to the internet.

GET /api/v1/state: observed, requested, transmitted and heating state.
GET /api/v1/capabilities: supported command names as JSON array.
GET /api/v1/diagnostics: diagnostic snapshot.
POST /api/v1/commands: Content-Type: text/plain, body exact uppercase command name. JSON result confirms transmission only. Errors: 400 invalid command, 401 unauthorized, 415 unsupported content type, 422 unsupported command, 503 radio failure or missing token.

Legacy GET control URLs are removed for safety. The root page uses the authenticated v1 API. No automatic command retries. HTTP server port comes from Config. API responses are JSON; the command request is plain text to avoid adding a JSON parser for a single scalar.

GET /api/v1/device/name: configured display name as UTF-8 plain text, public so the login page can display it. No credentials or appliance state are exposed.

GET /web-config: public frontend bootstrap configuration, no secrets. Returns API base, web timing settings and token length policy.
