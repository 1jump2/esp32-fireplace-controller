# MQTT interface

The topic root is <configured prefix>/<deviceId>, with the default prefix home/fireplace. The hardware-derived device ID also identifies the MQTT client. Retained publications: availability (online/offline, with broker last will), capabilities (JSON command array), state (observed power), requested, transmitted, heating. All power values are ON/OFF/UNKNOWN. Availability describes the controller connection, not appliance health.

The previous fixed topics and platform-specific discovery are removed. Clear obsolete retained discovery and command messages on the broker manually. Broker credentials are required; use a trusted isolated network and per-device ACLs. Transport is currently plaintext TCP, not TLS.

Inbound control is deliberately disabled: PubSubClient 2.8 does not expose the retained flag in its callback, so stale retained commands cannot safely be rejected. No command subscription is made. A transport supporting retained-message inspection is required before enabling control. Retry scheduling is cooperative, but individual synchronous connection attempts can block. The previous retry-count setting is unused pending retry-policy review. Existing local secrets.h fallback remains temporary.
