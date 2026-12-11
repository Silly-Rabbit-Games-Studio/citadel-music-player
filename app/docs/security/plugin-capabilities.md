# Plugin capability policy

Source, filter, and output registration are allowed by default. Provider-token access, file uploads, and direct
network access are denied by default because they expand the account and privacy boundary. A later isolated helper
process may receive a narrowly scoped capability grant after user approval.
