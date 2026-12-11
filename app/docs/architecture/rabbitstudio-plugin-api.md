# Rabbit Studio plugin boundary

Plugins use a versioned C ABI and a manifest that declares platform, requested capabilities, and resource budgets.
Provider tokens, file uploads, and network access are denied by default. A plugin crash changes its state to disabled
and is recorded as a structured diagnostic.

This milestone validates manifests and host state. It does not yet launch third-party plugin code in a helper process;
that isolation is required before loading untrusted plugins in a release build.
