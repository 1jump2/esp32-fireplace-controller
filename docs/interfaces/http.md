# HTTP API v1

All API routes require Authorization: Bearer <token>. The token is stored separately in credentials (http_token), minimum 32 characters. Without a configured token the API fails closed (503). Use a cryptographically random token. Provisioning remains outstanding. HTTP is plaintext; restrict to an isolated trusted network, never expose to the internet.

GET /api/v1/state: observed, requested, transmitted and heating state.
GET /api/v1/capabilities: supported command names as JSON array.
GET /api/v1/diagnostics: diagnostic snapshot.
POST /api/v1/commands: Content-Type: text/plain, body exact uppercase command name. JSON result confirms transmission only. Errors: 400 invalid command, 401 unauthorized, 415 unsupported content type, 422 unsupported command, 503 radio failure or missing token.

Legacy GET control URLs are removed for safety. The root page uses the authenticated v1 API. No automatic command retries. HTTP server port comes from Config. API responses are JSON; the command request is plain text to avoid adding a JSON parser for a single scalar.

The root HTML document is rendered server-side. No public configuration or device-name API is exposed.

## Raw RF diagnostics (experimental)

Supervised use only, with the appliance safely off and cool before the test.
Do not use raw replay for unattended heating. No automatic replay, retries or
persistence. Each new accepted capture replaces the previous capture.

- POST /api/v1/rf/capture: empty request or application/x-www-form-urlencoded
  options: wait_ms (100–30000, default 10000), duration_ms (20–2000, default
  1500), quiet_ms (10 to less than duration_ms, default 80), threshold_dbm
  (-110 to -20, default -65), pulse_limit (2–4096, default 4096).
  Returns 202 with capture id and armed status. Capture runs in the controller loop.
- GET /api/v1/rf/capture: returns id, status, active radio configuration,
  options, peak live RSSI, pulse count, duration_us and pulses_us. Positive
  durations mean high GDO0 level; negative durations mean low level.
  Only complete captures expose replayable pulses. Modulation is the CC1101
  enum value (3 = ASK/OOK). Capture data is volatile and cleared on reboot.
- POST /api/v1/rf/transmit: Content-Type: text/plain, body the decimal id
  from a complete capture. Explicitly replays that capture once, at the active
  configured frequency and power. Returns transmitted=true only if the
  radio and RMT operations complete; not proof of appliance acknowledgement.
  Raw transmission invalidates decoded appliance state.

Status values: empty, armed, receiving, complete, timeout, overflow,
duration_limit, failed. 409 radio_busy while a capture owns the radio;
409 capture_not_available for stale/non-complete ids; 422 raw_modulation_unsupported;
400 invalid options/id; 503 hardware or resource failure. Ordinary profile
commands are rejected while capture is active.

The raw transport currently supports ASK/OOK only, independently of the profile
name. FSK requires a different representation of carrier presence and is not
replayed as OOK. Frequency, modulation, data rate, bandwidth and output power
are inherited from the active profile, not overridden through the network.
This avoids arbitrary RF transmission settings. The capture uses a 5 ms rolling
pretrigger edge history, live RSSI qualification, and an RSSI quiet interval.
The noise margins and threshold may require supervised adjustment. A completed
capture is not proof that a remote's entire message was received. The duration
limit and overflow reject incomplete captures rather than replaying them.
RMT hardware generates microsecond-level replay timing; capture timestamps
are GPIO interrupts, subject to interrupt latency and CC1101 demodulator
limitations. Physical waveform fidelity and appliance compatibility are
unverified. Normal packet configuration is restored on exit.

### Raw RF configuration

Authenticated GET `/api/v1/rf/config` returns current experimental OOK settings. POST form with `action=apply` or `action=save` and all returned editable fields (excluding `supported` and `max_power_dbm`). Boolean fields use 0/1. `action=defaults` and `action=diagnostic` take no other fields and apply temporarily. Save persists the submitted settings in a versioned NVS record. Changes invalidate existing captures; raw operations use the experimental settings and restore the packet command profile afterward. Raw modulation remains OOK-only. Automatic threshold measures background for 500 ms before arming, and fixed-window capture records until the duration limit. Live RSSI is available during capture, not while idle. Diagnostic preset uses the probe's modem rate, bandwidth and AGC register values, not an identical capture algorithm. No physical verification or regulatory compliance certification is implied.

### Saved raw RF commands

Authenticated GET /api/v1/rf/library returns availability, slot_count, max_slots and occupied slot metadata. POST form actions: expand (adds two slots, initially 12), save (slot, capture_id, replace=0/1), rename (slot, name, max 64 bytes), clear (slot), replay (slot, revision from GET). A stale replay revision is rejected instead of transmitting a newly replaced signal. Slots are numbered from one; an empty name restores the numbered label. Save is explicit and requires the matching completed in-memory capture. In the web interface, capture and test using the single RF capture panel, select a numbered slot and use Assign to button. Replacing a saved record requires confirmation. Numbered buttons never initiate capture. Replay is explicit, with no retry or automatic transmission on boot. Each versioned LittleFS record holds the original signed pulse timings, duration and RF settings, with a checksum and verified temporary-file write before atomic replacement. Existing packet commands, raw configuration and volatile capture are unaffected by replay of saved commands. Storage capacity is bounded by the existing filesystem partition and a 256-slot resource limit. Blank partitions alone are formatted; existing unreadable storage is not erased. Only one waveform is loaded into RAM at a time. Physical verification is required, particularly persistence and replay following reboot.

Waveform validation accepts consecutive runs of the same RF output level, as supported by the RMT encoder. The signed timings are preserved unchanged. Invalid lengths, zero-length runs, inconsistent durations and incompatible RF settings remain rejected. HTTP errors include a machine-readable reason displayed by the browser.

#### Optional named child signals

The GET library response preserves the original direct `slots` array and adds `children` (records with a positive child identifier) and `max_records`. A direct signal uses child 0 or an omitted child field; existing direct files and API requests remain valid. To add a named child, POST `action=add_child`, `slot`, `capture_id`, `name`. To replace, rename, clear or replay a child, include its positive `child` identifier with the existing action fields. Each child independently stores the exact waveform and RF settings using the same record format and replay transport. Direct signals coexist with children and are not silently moved or deleted. The shared record ceiling is 256, subject to actual filesystem space; there is no per-parent child count limit. Child names are required; direct names remain optional. The web assignment panel selects a parent, then direct signal, existing child or new named child. Deleting a child does not affect its siblings or the direct signal. No automatic state inference or transmission is introduced.

The web interface does not poll while idle. It reads capture status only during calibration, arming and reception, stops on terminal status or connection failure, and refreshes appliance state after explicit transmissions. Manual Refresh status or Refresh capture resynchronises the interface; failed writes are never retried automatically. Radio actions remain unavailable while an active capture owns the hardware.
