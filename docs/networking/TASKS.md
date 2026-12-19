# Advanced Networking — Implementation Tasks

این سند جزئیات شبکه را نگه می‌دارد. اولویت کل پروژه و معیار Done در [ممیزی و Backlog اصلی](../PROJECT_AUDIT_AND_PRIORITY.md) است.

## Architecture decision

- [x] CoreDeck فقط Coreهای اجرایی را مدیریت می‌کند: Xray، sing-box/sing-box-lx و Tor.
- [x] Lantern، Psiphon، Aether و کلاینت‌های مستقل مشابه Runtime، سرویس تحت مدیریت یا Chain Hop نیستند.
- [x] کشف، تست، انتخاب مسیر، ذخیره هویت، DNS، Route، TUN و Kill Switch مسئولیت خود CoreDeck است.
- [x] قابلیت‌های Fork فقط پس از تطبیق نسخه و Build Tag باینری فعال می‌شوند.
- [x] Listenerهای داخلی فقط روی Loopback ساخته می‌شوند مگر کاربر صریحاً خلاف آن را تنظیم کند.

## Verified implementation in master — 2026-12-19

موارد زیر از روی سورس بررسی شده‌اند؛ هیچ Build یا Test اجرا نشده است.

### Core/runtime compatibility

- [x] sing-box-lx به نسخهٔ تأییدشدهٔ `1.14.9-lx.56` Pin شده است؛ نصب از Tag دقیق Release انجام می‌شود، نه `releases/latest`.
- [x] Asset بر اساس OS/Architecture انتخاب و Digest منتشرشده بررسی می‌شود؛ استخراج مرحله‌ای، Version Probe و Rollback وجود دارد.
- [x] Runtime Probe نسخه و Build Tagها را بررسی می‌کند؛ Fork ناشناخته یا Tag ناقص رد می‌شود.
- [x] قابلیت‌های MASQUE، AmneziaWG و XHTTP در Registry عمومی sing-box قرار ندارند و برای sing-box-lx جدا هستند.
- [x] انتخاب sing-box-lx Fail-Closed است؛ نبود باینری منتخب نباید به sing-box رسمی Fall back کند.
- [x] اعتبارسنجی بومی کانفیگ پیش از Start با executable منتخب انجام می‌شود: Xray `run -test -config`، sing-box `check -c` و Concord test mode.

### WARP identity and MASQUE

- [x] WARP registration، refresh، license update و device removal در `WarpManager` پیاده‌سازی شده‌اند.
- [x] کلید P-256 تولید و کلید عمومی Endpoint بررسی می‌شود؛ Endpoint و tunnel address دریافت و خانواده/طول Prefixهای IPv4/IPv6 اعتبارسنجی می‌شوند.
- [x] درخواست‌های WARP API می‌توانند از SOCKS یک Instance یا Tor عبور کنند؛ ثبت نیازمند پذیرش صریح شرایط سرویس است.
- [x] حساب با AES-256-GCM رمز می‌شود؛ کلید تصادفی ۲۵۶ بیتی در Linux Secret Service از طریق `secret-tool`، در Windows با DPAPI و در macOS با Keychain بومی نگهداری می‌شود.
- [x] نوشتن Secret Store پس از ذخیره دوباره خوانده و تطبیق داده می‌شود؛ نبود Secret Store باعث توقف امن می‌شود و فایل کلید خام جایگزین نمی‌شود.
- [x] فایل حساب و کلید آن در Backup معمولی قرار نمی‌گیرند؛ شناسهٔ غیرمحرمانهٔ Keyring برای جابه‌جایی پوشهٔ Portable در همان حساب سیستم‌عامل حفظ می‌شود.
- [x] Builder برای MASQUE پارامترهای P-256، IP، TLS SNI، URI، H2/H3، MTU، network list، idle timeout و UDP fragmentation را تولید و بررسی می‌کند.
- [x] `keep_alive_period` برای H2 رد می‌شود؛ این پارامتر فقط در مسیر QUIC/H3 پذیرفته می‌شود.
- [ ] **محدودیت API:** ثبت WARP مصرف‌کننده از `api.cloudflareclient.com/v0a4471` استفاده می‌کند. این API قرارداد عمومی پایدار و نسخه‌دار نیست؛ تغییر سمت Cloudflare می‌تواند Enrollment را بشکند. این API با Cloudflare One/Zero Trust متفاوت است.
- [x] Linux Secret Service، Windows DPAPI و macOS Keychain پیاده‌سازی شده‌اند؛ macOS Keychain از `kSecAttrAccessibleWhenUnlockedThisDeviceOnly` استفاده می‌کند و کلید را Sync نمی‌کند.
- [ ] اجرای واقعی MASQUE H2 و H3 با حساب ثبت‌شده، شبکه‌های محدود و IPv4/IPv6 باید روی سیستم هدف تأیید شود.

### XHTTP, REALITY and AmneziaWG

- [x] XHTTP mode و transport options در Builder و Server Editor اضافه شده‌اند و برای sing-box-lx به Build Tag `with_xhttp` وابسته‌اند.
- [x] REALITY hybrid `key_share` فقط برای sing-box-lx تأییدشده و دارای Tag لازم قابل تولید است.
- [x] AmneziaWG پارامترهای J/S/H/I، masquerade و header protection را تولید می‌کند.
- [x] AWG generation باید صریحاً `2.0` یا `3.x` باشد؛ AWG 1.x در این Runtime پشتیبانی نمی‌شود. پارامترهای مختص 3.x در پروفایل 2.0 رد می‌شوند.
- [x] تست‌های Builder برای MASQUE H2/H3، XHTTP، REALITY و AWG generation نوشته شده‌اند.
- [x] Import فایل‌های WireGuard/AmneziaWG `.conf` با انتخاب صریح نسل، پشتیبانی چند Peer، اعتبارسنجی کلید/CIDR/Endpoint، نگاشت فیلدهای AWG و ذخیرهٔ اتمیک اضافه شد.
- [ ] هر ترکیب XHTTP/REALITY/AWG باید با سرور واقعی و همان نسخهٔ Core آزمایش شود؛ تست Builder به‌تنهایی سازگاری سرور را اثبات نمی‌کند.

### Connection intelligence

- [x] Auto Select دیگر صرفاً از آخرین نتیجهٔ ذخیره‌شده انتخاب نمی‌کند؛ سرورهای سازگار را با Core انتخاب‌شده و مسیر واقعی Tunnel آزمایش می‌کند.
- [x] Probeها با هم‌زمانی محدود اجرا می‌شوند؛ سقف پیش‌فرض ۵۰ Candidate، سقف قابل تنظیم ۱۰۰ و concurrency پیش‌فرض ۲ است.
- [x] پنج Candidate برتر یک بار دیگر برای سنجش پایداری بررسی می‌شوند؛ تاریخچهٔ موفقیت/شکست و jitter در امتیازدهی لحاظ می‌شود.
- [x] کاربر می‌تواند انتخاب خودکار را لغو کند؛ لغو، Probeهای در حال اجرا را تا پایان/Timeout منتظر می‌گذارد و Probe جدیدی زمان‌بندی نمی‌کند.
- [x] Network fingerprint از نام Interface و آدرس‌های فعال Hash می‌شود؛ آدرس خام ذخیره نمی‌شود. تغییر شبکه هنگام Probe باعث عدم اعمال نتیجه می‌شود.
- [x] Last-known-good به تفکیک Profile و Network fingerprint ذخیره و در Probe بعدی در ابتدای صف قرار می‌گیرد.
- [ ] Probe مستقل DNS، TCP، TLS و QUIC/UDP با طبقه‌بندی خطاها هنوز کامل نیست.
- [x] Auto Select پس از دو دور Tunnel probe، برای سه گزینهٔ برتر آزمون Throughput محدود اجرا می‌کند و نتیجه را در امتیاز نهایی وارد می‌کند.
- [ ] packet loss واقعی، fallback خودکار پس از قطع اتصال و reconnect policy هنوز کامل نیست؛ Auto Select همچنان با درخواست کاربر آغاز می‌شود.
- [ ] Network fingerprint بر پایهٔ Interface/IP است و ممکن است با تغییر DHCP یا IPv6 privacy address عوض شود؛ تطبیق پایدار SSID/Gateway برای همهٔ OSها هنوز وجود ندارد.

### Tor and chains

- [x] Tor یک سرویس مستقل CoreDeck است، نه Instance عادی قابل حذف.
- [x] Bridge/Transport scanner، Smart Connect، Control Port، Bootstrap status، New Identity و SOCKS/HTTP endpoint در سورس وجود دارند.
- [x] Tor به‌عنوان dependency یک Instance و Chain قابل استفاده است؛ Start order و Stop order از Dependency Graph استخراج می‌شوند.
- [x] در صورت نامعتبر بودن Dependency Graph، Stop All به حالت توقف امن همهٔ Processها می‌رود؛ در Crash/Exit بالادست، اگر Graph قابل حل نباشد سایر Processهای مدیریت‌شده نیز متوقف می‌شوند تا Route معیوب باقی نماند.
- [x] Auto Select برای Chain، کل زنجیره را با HTTP Data Plane probe می‌کند؛ وابستگی‌های Instance/Tor باید Running و آماده باشند.
- [ ] Bootstrap، هر Pluggable Transport نصب‌شده، Exit IP، New Identity و Chain باید روی شبکهٔ واقعی کاربر تأیید شوند؛ این کار از راه دور بدون شبکهٔ هدف قابل اثبات نیست.
- [x] گزارش مستقل TCP/Real/Speed هر Hop در کنار نتیجهٔ کل Chain در `ChainDialog.qml` نمایش داده می‌شود.

## DNS policy

- [~] Structured DNS policy and per-core translation implemented in `src/domain/dns_policy.*`.
- [x] DNS policy is validated before Instance/Profile persistence and again by the selected config builder.
- [x] Sing-box hostname endpoints require a direct literal-IP bootstrap resolver; missing references and cycles are rejected.
- [x] Xray-only legacy fields are preserved for Xray and explicitly rejected by sing-box where they cannot be translated.
- [x] Instance UI includes a bootstrap-aware DoH preset; Profile defaults use the same schema.
- [ ] Run the written DNS policy unit tests and validate generated configs with the installed Xray/sing-box executables after maintainer approval.
- [ ] Verify DNS traffic path and OS-level leak behavior on the target network.

## Remaining implementation order

1. [ ] تکمیل P1-06: DNS/TLS/UDP probes، packet-loss، fallback و recovery؛ Throughput محدود Auto Select اضافه شده است.
2. [ ] تکمیل P1-05: پذیرش زندهٔ AWG 2.0/3.x با سرورهای واقعی و گسترش ماتریس فیلدهای vendor در صورت نیاز.
3. [ ] تکمیل P1-07/P1-08: پذیرش واقعی Tor/Chain روی شبکه هدف؛ نمایش per-hop در UI پیاده‌سازی شده است.
4. [~] P2-01: DNS Policy ساختاری، ترجمهٔ Xray/sing-box، Bootstrap و validation اضافه شد؛ تست Native Core و Leak Diagnostics باقی است. سپس P2-02 تا P2-05: leak diagnostics، Kill Switch و Linux Global TUN.
5. [ ] تکمیل تست‌های integration در محیط واقعی؛ تست‌ها نوشته شده‌اند اما اجرا نشده‌اند.

## Research references

- [sing-box-lx pinned release](https://github.com/Leadaxe/sing-box-lx/releases/tag/v1.14.9-lx.56)
- [sing-box-lx configuration reference](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/lx-config.md)
- [IRBlock — USENIX Security 2025](https://www.usenix.org/conference/usenixsecurity25/presentation/tai)
- [Tor Project guidance for censored regions](https://support.torproject.org/tor-browser/circumvention/connecting-from-censored-regions/)

## Verification policy

- Tests may be written or updated, but must not be executed without explicit maintainer approval.
- No build or CI was run for this implementation batch.
- A feature is not runtime-verified until the selected Core's native checker and the real data plane have both been validated on the target network.
- No standalone VPN/proxy client application may be added as a managed runtime or Chain Hop.
