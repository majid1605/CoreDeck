# Profile and Proxy Chain archives

This document describes the portable JSON formats used by CoreDeck for cross-Profile backup and restore.

## Profile archive

- Format: `coredeck.profile`
- Current version: `1`
- Default extension: `.coredeck-profile.json`
- Export entry point: Profile context menu → **Export Profile**
- Import entry point: Profile page or sidebar → **Import Profile**

A Profile archive contains the Profile name and every server entry in that Profile. Each server includes its source ID, protocol, endpoint, enabled/pinned state, sort order, and protocol settings.

Dependency references in settings are source IDs:

- Chain entries use `serverIds` for their ordered direct Hops.
- Routed servers use `dialerServerIds` for their ordered dial-through Hops.

Import validates the complete dependency graph before opening a transaction, creates new IDs, remaps both dependency fields, and saves non-Chain servers in dependency order. Chain entries are saved after their Hops. Disabled routes and their disabled dependencies are preserved without allowing an enabled route to depend on a disabled Hop.

Subscription URLs, credentials used to fetch subscriptions, and refresh schedules are deliberately not included. Servers that originally came from a subscription are imported as ordinary manual servers. This keeps the archive self-contained without creating or changing subscription sources.

## Proxy Chain archive

- Format: `coredeck.proxy-chain`
- Current export version: `2`
- Import compatibility: versions `1` and `2`
- Default extension: `.coredeck-chain.json`
- Export entry point: Chain server context menu → **Export Proxy Chain**
- Import entry point: Profile context menu → **Import Proxy Chain**

The Chain definition stores the ordered direct Hops in `chain.settings.serverIds`. The `hops` array contains every server required to restore the route, including transitive dial-through dependencies referenced by a Hop's `dialerServerIds`.

Import reconstructs and validates the dependency graph before writing anything. It processes dependencies before the servers that use them, remaps dial-through IDs and the Chain's ordered direct Hop IDs, reuses equivalent enabled servers already in the target Profile where safe, and creates the Chain only after all dependencies have been resolved. It rejects missing, duplicate, unused, nested, disabled, or cyclic dependencies rather than silently creating a broken route.

Version 1 archives are accepted when they contain a complete dependency set. A legacy archive that references a dial-through Hop it did not include is rejected with a dependency error.

## Clipboard and dependency safety

Single-server JSON clipboard copy is intended for direct servers. A server with a dial-through route cannot be copied as an isolated JSON object because its Hop IDs belong to the source Profile. Use **Export Profile** to move that server with its dependencies. Proxy Chains use their dedicated archive.

Pasting a routed server JSON entry is allowed only in its source Profile, where its Hop IDs can still be resolved and validated. Moving a server to another Profile is blocked when it uses dial-through Hops or is itself referenced by a Chain or another dial-through route.

CoreDeck also prevents disabling or removing a server while another Chain or dial-through route depends on it. Remove or edit the dependent route first. A group removal is allowed when all dependent entries are included in the same operation.

## Sensitive data

Server settings may contain passwords, UUIDs, private keys, and other credentials. Export dialogs require confirmation and warn that the resulting archive must be stored securely. The JSON files are not encrypted.
