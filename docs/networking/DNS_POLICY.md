# CoreDeck DNS Policy v1

The DNS policy is stored in each Instance as `dnsJson`. A Profile may hold the same document as defaults inherited by newly created Instances. The policy is validated in the domain layer, enforced by the repositories, and translated by the selected core builder. It is not an arbitrary JSON passthrough.

## Backward compatibility

The legacy format remains accepted:

```json
{
  "servers": ["1.1.1.1", "8.8.8.8"]
}
```

Bare IP addresses and hostnames are interpreted as UDP DNS on port 53. Existing Xray DNS fields `hosts`, `queryStrategy`, `disableFallback`, `disableFallbackIfMatch`, and `clientIp` are retained for Xray where supported. Xray-only `geosite` selectors and `skipFallback` are explicitly rejected by the sing-box builder rather than silently discarded.

## Structured policy

```json
{
  "strategy": "prefer_ipv4",
  "final": "cloudflare",
  "disableCache": false,
  "independentCache": false,
  "servers": [
    {
      "tag": "bootstrap",
      "address": "udp://1.1.1.1:53",
      "detour": "direct"
    },
    {
      "tag": "cloudflare",
      "address": "https://cloudflare-dns.com/dns-query",
      "addressResolver": "bootstrap",
      "detour": "proxy"
    }
  ],
  "rules": [
    {
      "domainSuffix": ["example.org"],
      "server": "bootstrap"
    },
    {
      "domain": ["full:internal.example"],
      "server": "cloudflare"
    }
  ]
}
```

### Supported fields

- `strategy`: `auto`, `prefer_ipv4`, `prefer_ipv6`, `ipv4_only`, `ipv6_only`, or `as_is`. `auto` defaults to `as_is`; Xray supports only `as_is`, `ipv4_only` and `ipv6_only`, so preference strategies are rejected for Xray rather than approximated.
- `final`: tag of the default DNS server; defaults to the first server.
- `servers`: 1–8 server strings or objects.
- `address`: bare UDP host/IP, or `udp://`, `tcp://`, `tls://`, `https://`, or `local`.
- `tag`: unique tag containing letters, digits, underscore or hyphen.
- `detour`: `direct` or `proxy`; proxy detour is supported by sing-box only.
- `addressResolver`: sing-box-only bootstrap resolver tag. Required for sing-box DNS endpoints addressed by hostname. Resolver dependencies must be valid and acyclic.
- `domains`: per-server domain selectors. Supported prefixes: `full:`, `domain:`, `keyword:`, `regexp:`; Xray's `geosite:` is preserved but cannot be translated to sing-box without a matching rule-set.
- Xray's DNS module `tag` and explicit per-server `tag` values are preserved for imported Xray profiles; these tags are not emitted as generic sing-box DNS fields.
- The policy's `final` resolver is represented by reordering the Xray server list because Xray uses ordered server fallback rather than a sing-box-style final tag.
- `insecure`: intentionally unsupported. CoreDeck does not permit disabling DNS TLS certificate verification through this portable policy.
- `rules`: up to 128 resolver-selection rules with `domain`, `domainSuffix`, `domainKeyword`, `domainRegex`, or `ipCidr`, plus a required `server` tag. Selector values across these fields are alternatives (OR); CoreDeck emits equivalent per-selector sing-box rules so no implicit AND semantics are introduced.
- `disableCache`, `independentCache`: cache controls. `independentCache` is sing-box-specific.

### Core compatibility

| Capability | Xray | sing-box |
|---|---|---|
| UDP / TCP | Yes | Yes |
| HTTPS DNS | Yes | Yes |
| TLS DNS | No (rejected) | Yes |
| Local resolver | No (rejected) | Yes |
| Per-server proxy detour | No (rejected) | Yes |
| `addressResolver` bootstrap | No (rejected) | Yes |
| Explicit final resolver | First server is reordered to the front | Native `final` tag |
| Independent DNS cache | No (rejected when enabled) | Yes |
| Domain / suffix / keyword / regex selection | Yes, mapped to server domains | Yes, mapped to DNS route rules |
| IP-CIDR DNS resolver selection | No (rejected) | Yes |
| Static Xray `hosts` map | Yes | No (rejected) |
| Xray `geosite:` selector | Yes | Requires explicit sing-box rule-set; not auto-converted |

The builder must reject a policy that cannot be represented by the selected core. It must never silently omit a DNS rule, disable certificate verification, or switch to a different resolver.

## Security and loop prevention

- DNS endpoints should use IP addresses for bootstrap servers.
- Hostname endpoints used by sing-box require an explicit `addressResolver` that ultimately reaches a literal-IP endpoint.
- Resolver references are checked for missing tags, self-reference and cycles.
- DNS server URLs cannot include embedded credentials, query strings or fragments.
- DNS TLS certificate verification cannot be disabled by this schema.
- The current v1 portable policy does not promise equivalent DNS detour behavior across Xray and sing-box; unsupported combinations are rejected per core.
- DNS policy correctness does not itself prove the absence of OS-level DNS leaks. Leak diagnostics, interface routing and Kill Switch are separate P2 tasks.

## Current implementation boundary

The policy is compiled into both core schemas from the same validated document. Xray and sing-box have separate compatibility errors. Native core validation still runs before Instance startup and remains authoritative for the installed binary version. The unit test suite covers parsing, mapping, unsupported semantics and resolver-loop detection; it has not been executed as part of this source-only implementation.
