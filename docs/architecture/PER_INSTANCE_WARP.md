# Per-instance Cloudflare WARP architecture

## Scope and ownership

CoreDeck's WARP service registration and account lifecycle are owned by
`WarpManager` (`src/runtime/warp_manager.*`). It registers a device with the
configured Cloudflare-compatible API, persists the account payload, and exposes
the registration state to the UI controller. The account payload is encrypted
separately from profile server credentials.

Per-instance routing is owned by the instance application policy and the normal
sing-box runtime pipeline:

- `src/application/instance_warp_policy.h` decides whether a profile contains
  the managed WARP server and resolves the effective server chain for an
  instance.
- `src/ui/application_controller_instances.cpp` validates the requested
  instance configuration and resolves the effective chain before saving or
  starting it.
- `src/ui/application_controller_warp.cpp` exposes WARP status and performs
  the per-instance enable/disable operation.
- `src/core/singbox_adapter.cpp` and the existing sing-box configuration
  builder serialize the resolved server chain into the runtime configuration.

The WARP server is a normal managed MASQUE server in the selected Profile.
Enabling WARP for an Instance prepends that managed server to the resolved
outbound chain; it does not globally replace the selected server or mutate
other Instances. The instance's `warpEnabled` flag is persisted independently.

## Runtime path contract

The effective path for an eligible WARP-enabled Instance is:

1. Load the Instance and its assigned Profile.
2. Load the Profile's servers through `ProfileRepository::servers()`.
   Credential-bearing `settingsJson` is decrypted by the repository before
   the Server objects are returned to application policy code.
3. Find the managed server by protocol `masque` and the
   `settingsJson.warpManaged == true` marker.
4. Resolve the Instance's selected server or chain using the existing
   `resolveInstanceServers()` rules.
5. If WARP is enabled, prepend the managed WARP server unless it is already
   part of the effective chain. Reject a disabled managed server.
6. Pass the resulting ordered server list through the existing sing-box
   adapter/configuration pipeline and launch the selected verified
   sing-box-lx runtime.

The managed WARP hop is therefore an explicit first hop, followed by the
Instance's original selected server/chain. WARP is not inserted when the
Instance flag is false.

## Why singbox_config_builder.cpp is unchanged

The per-instance policy is deliberately implemented before configuration
serialization. The existing builder receives a resolved ordered list of
servers and serializes that list using its established protocol handling.
Adding a second WARP-specific branch inside
`singbox_config_builder.cpp` would duplicate routing policy, couple the
builder to Instance persistence, and risk changing normal sing-box output.

The builder should only change if the sing-box-lx MASQUE wire-format contract
itself changes or a focused builder test demonstrates a serialization defect.
Instance eligibility, insertion order, and fail-closed behavior belong in the
application policy and its tests, not in the generic builder.

## Fail-closed rules

The application must reject enabling or starting per-instance WARP when any
required condition is missing:

- The Instance must use the sing-box core.
- A WARP account must be registered and readable.
- A verified sing-box-lx runtime must be selected; upstream sing-box is not
  treated as an equivalent MASQUE-capable runtime.
- The Instance must have an assigned Profile and a valid selected server.
- A custom raw configuration override is rejected because it bypasses the
  generated routing path.
- A managed WARP server must exist in the assigned Profile and be enabled.
- A server whose credential settings could not be decrypted must not be
  treated as an ordinary plaintext server or silently overwritten.

A failed check must return an actionable error and must not silently start the
Instance without the WARP hop. Disabling WARP only changes that Instance's
`warpEnabled` flag; it must not delete the managed Profile server or the
registered account.

## Credential encryption interaction

Profile server credential encryption uses `SecretBox` with AES-256-GCM and
the `enc:v1:` envelope. The key is held by the operating system credential
store. `ProfileRepository::servers()` and `allServers()` call
`openSettings()` while materializing Server objects, so policy code receives
the authenticated plaintext settings JSON when decryption succeeds.

Consequently, `isManagedWarpServer(const Server&)` must inspect the
**decrypted** `server.settingsJson` value. It must not attempt to parse the
database's raw `enc:v1:` envelope. This is why the marker check belongs after
repository materialization. If decryption fails, the repository sets
`credentialsReadable=false` and reports the error; save operations refuse to
overwrite that server. Do not downgrade an encrypted-looking but malformed or
unauthenticated value to plaintext.

The WARP account itself has a separate encrypted account file and OS-managed
key lifecycle in `WarpManager`; do not conflate its `CDW1` file format with
the profile credential `enc:v1:` envelope.

## Testing expectations

Automated tests should cover:

- Managed MASQUE marker detection on materialized (decrypted) server settings.
- No WARP insertion when the Instance flag is false.
- Exactly one WARP hop when enabled, including when it is already in the
  selected chain.
- Rejection of missing or disabled managed WARP servers.
- Rejection of non-sing-box, unregistered, unverified-runtime, and raw-config
  cases.
- Credential decryption failure remaining fail-closed and refusing overwrite.

Machine acceptance still requires a real registered WARP account, a verified
sing-box-lx binary, and a real network path. CI tests cannot prove Cloudflare
account registration or successful traffic through a live WARP endpoint.

## MASQUE carrier and alternative-engine policy

MASQUE is a first-class WARP transport in CoreDeck and must not be removed
as part of any runtime reliability work. The managed server remains a
sing-box-lx MASQUE outbound, with the carrier preference exposed as
`warp/vhttp`:

- `auto`: delegate carrier selection to the MASQUE runtime.
- `h3`: use HTTP/3 over QUIC/UDP.
- `h2`: use HTTP/2 over TCP for networks where QUIC/UDP is unavailable or
  filtered.

The selected carrier is applied to every member of an automatic endpoint
failover pool. Endpoint TCP probing is only a preliminary filter; it does not
prove that the MASQUE handshake or data plane works. The sing-box-lx URLTest
group is responsible for testing real HTTPS through each MASQUE tunnel and
selecting a healthy member. A successful WARP exit-IP check remains the
user-visible end-to-end verification.

### Aether is an alternative runtime, not a reason to remove MASQUE

Aether is evaluated as a possible separately managed WARP runtime. Its
MASQUE mode is relevant, and its HTTP/2 mode may be useful on networks that
block QUIC. It must not be introduced by silently replacing the current
MASQUE path or by treating a SOCKS listener as proof of a working tunnel.

Before enabling Aether in production, an implementation must prove all of the
following:

- It can safely consume or migrate the existing Cloudflare device identity,
  private key, token, assigned tunnel addresses, and endpoint public key.
  If it cannot, the UI must make the separate registration/device lifecycle
  explicit; it must not create an invisible second WARP device.
- Linux and Windows binaries are pinned to an immutable upstream release,
  verified by SHA-256, packaged with the exact applicable license and
  corresponding source/offer obligations, and checked by CI.
- The process is started and stopped through CoreDeck's managed lifecycle,
  with bounded startup/shutdown, crash detection, restart policy, and
  owner-only identity/config permissions.
- Its SOCKS5 listener binds only to loopback and is health-checked with an
  actual request through the tunnel, not merely a listening-port probe.
- Per-Instance routing and dependency shutdown semantics remain correct.
  A shared Aether process means shared WARP identity/tunnel; genuinely
  independent WARP identities require isolated processes, config files, and
  ports per Instance.
- The existing sing-box-lx MASQUE path remains available as a selectable
  backend until Aether has passed the same functional and regression tests.

Aether is AGPL-3.0. CoreDeck is MIT-licensed, so distributing Aether requires
preserving its license and complying with the source and corresponding-source
requirements for the exact shipped binary and any modifications. No Aether
source is copied into CoreDeck by this architecture decision.

The implementation must not claim that Aether is a drop-in replacement until
identity compatibility, process lifecycle, Windows/Linux packaging, live
data-plane checks, and license compliance have all been verified.
