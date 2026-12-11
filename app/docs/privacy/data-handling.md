# Data handling

Project files contain scenes, profiles, hotkeys, and public provider metadata. They must not contain passwords, OAuth
codes, access tokens, refresh tokens, or provider cookies. Account secrets belong in the operating system credential
store. Logs and diagnostics use identifiers and redacted byte counts rather than secret contents.
