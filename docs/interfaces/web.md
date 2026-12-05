# Local web interface

The root page is a responsive HTML document with separate CSS and JavaScript assets stored in firmware flash. It uses the v1 HTTP API exclusively. Enter a provisioned bearer token to load capabilities and state. The token stays in page memory, not local storage, cookies or URLs. Disconnect or reload to clear it. Commands are generated from capabilities and sent only on explicit clicks; failed or uncertain requests are never automatically retried. State polling is at the configured web polling interval while connected. Diagnostics are loaded on demand. No external assets or dependencies.

The page itself is public, but API access requires a token. Plain HTTP is not encrypted. Use an isolated trusted network only. Token provisioning, browser integration tests, compilation and supervised hardware validation remain outstanding. Source assets live in src/web/public. The PlatformIO pre-build script generates a header in the environment build directory; generated files are not committed. Web::registerRoutes serves the assets directly from flash using send_P. No filesystem upload is required. A restrictive content security policy disallows inline scripts and styles.

The document title and heading are populated from the configured device display name via the public display-name endpoint. No product name is duplicated in HTML or JavaScript.

The public /web-config bootstrap supplies API base, polling interval, request timeout and token length policy. The bootstrap itself has a fixed client-side discovery timeout because configuration is not yet available. Public assets are discovered recursively at build time from supported file types. JavaScript modules separate API transport, session lifecycle and rendering.
