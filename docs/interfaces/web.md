# Local web interface

The root page is a self-contained, responsive HTML document stored in firmware flash. It uses the v1 HTTP API exclusively. Enter a provisioned bearer token to load capabilities and state. The token stays in page memory, not local storage, cookies or URLs. Disconnect or reload to clear it. Commands are generated from capabilities and sent only on explicit clicks; failed or uncertain requests are never automatically retried. State polling is every three seconds while connected. Diagnostics are loaded on demand. No external assets or dependencies.

The page itself is public, but API access requires a token. Plain HTTP is not encrypted. Use an isolated trusted network only. Token provisioning, browser integration tests, compilation and supervised hardware validation remain outstanding. The page is copied into RAM when served; streaming flash assets can be considered if measured memory usage warrants it.
