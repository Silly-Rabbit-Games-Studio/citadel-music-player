# Account and token boundary

The project package never stores provider passwords, OAuth codes, access tokens, or refresh tokens. The provider
registry contains only public metadata and audited URLs.

`AccountVault` currently provides an in-memory test vault so account and redaction behavior can be exercised without
writing credentials to disk. The production vault adapter must use Windows Credential Manager/DPAPI, macOS Keychain,
or Linux Secret Service/KWallet before sign-in is enabled in a release build.

OAuth uses an external browser, loopback redirect, state validation, and a PKCE boundary. The current reference flow
returns the mock authorization code as a secure-memory test token; it is not yet a production provider token exchange.

The Medal bridge does not implement a private login flow. It opens Medal's own account page in the system browser. Its
local auto-clipping request carries Medal's public integration key in a request header, never in a project file or
ordinary diagnostic log; Medal passwords and session cookies remain outside Rabbit Studio.
