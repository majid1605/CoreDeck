# راهنمای شبکه پیشرفته CoreDeck

**وضعیت:** تحقیق و مشخصات طراحی/ادغام. قابلیت‌هایی که در این سند «برنامه‌ریزی‌شده» هستند هنوز پیاده‌سازی‌شده محسوب نمی‌شوند.

## ۱. هدف طراحی

مقابله با فیلترینگ نباید یک دکمه جادویی یا یک گزینه ثابت برای یک کشور باشد. روش مسدودسازی در ایران، روسیه و چین بر اساس ISP، اپراتور موبایل یا ثابت، مقصد، زمان و نوع پروتکل تغییر می‌کند. مسیری که امروز کار می‌کند ممکن است فردا مسدود یا محدود شود.

CoreDeck باید:
- ترافیک واقعی انتها‌به‌انتها را آزمایش کند، نه فقط TCP connect، پینگ ICMP یا موفقیت Handshake را؛
- دسترسی به سرور، برقراری تونل، صحت DNS، انتقال داده و IP خروجی را جداگانه اندازه بگیرد؛
- تنظیمات دستی و حالت خودکار اختیاری داشته باشد و علت انتخاب مسیر را نشان دهد؛
- هیچ تنظیمی را تضمین عبور از فیلترینگ یا ناشناس‌ماندن معرفی نکند؛
- فقط قابلیت‌هایی را نمایش دهد که نسخه موتور انتخاب‌شده واقعاً پشتیبانی می‌کند.

## ۲. وضعیت فعلی CoreDeck

در سورس فعلی شاخه master این موارد وجود دارند:
- اجرای مستقل Xray و sing-box برای هر Instance و اعتبارسنجی کانفیگ با فایل اجرایی انتخاب‌شده؛
- VLESS/REALITY، Fingerprintهای TLS و تنظیمات Transport در مسیر Xray؛
- ساخت کانفیگ sing-box برای Hysteria2، TUIC، AnyTLS، NaiveProxy، ShadowTLS، Shadowsocks، SSH و WireGuard Endpoint در فضای کاربر؛
- پارس لینک Hysteria2 و تنظیمات Port Hopping؛
- Fragmentation برای TLS در Xray و حالت‌های TCP/TLS در sing-box؛
- DNS و Routing اختصاصی هر Instance و زنجیره چندمرحله‌ای؛
- حالت Proxy از طریق Listener محلی SOCKS/HTTP.

Builder فعلی برای MASQUE/WARP، XHTTP و پارامترهای AmneziaWG مسیرهای محدود و وابسته به sing-box-lx دارد؛ این به معنی تکمیل Provisioning هویت WARP یا تشخیص دقیق Build Tag نیست. WireGuard فعلی یک Endpoint در فضای کاربر است و TUN سراسری سیستم نیست. مدیر TUN سراسری و چرخه کامل Kill Switch نیز هنوز وجود ندارد.

## ۳. پروتکل‌ها و محدودیت‌های واقعی

### ۳.۱ VLESS + REALITY

REALITY یک روش احراز/انتقال در مرحله TLS است که همراه VLESS استفاده می‌شود؛ خودش موتور VPN مستقل نیست. همه پارامترهای سرور باید بدون تغییر حفظ شوند: UUID، نام سرور/SNI، کلید عمومی، Short ID، Fingerprint، Flow و Transport. فیلد ناقص یا نامعتبر باید قبل از اجرا خطا بدهد.

پشتیبانی Xray و sing-box از توسعه‌های جدید Xray الزاماً یکسان نیست. فورک sing-box-lx سازگاری با REALITY جدید Xray، از جمله Hybrid Key Share با نام X25519MLKEM768 را اعلام کرده است. این رفتار به نسخه وابسته است و باید با بررسی واقعی موتور کنترل شود؛ CoreDeck نباید فیلدی را بی‌صدا حذف یا بازنویسی کند.

TLS Fragmentation برای Handshakeهای TCP/TLS کاربرد دارد و به همان شکل برای QUIC قابل استفاده نیست. Fragmentation، ECH و Fingerprint قابلیت‌های متفاوتی هستند و هیچ‌کدام تضمین نمی‌کنند شبکه اتصال را بپذیرد.

### ۳.۲ Hysteria 2

Hysteria 2 بر پایه QUIC است و بنابراین از UDP استفاده می‌کند. Obfuscation نوع Salamander دیتاگرام‌های QUIC را به‌هم می‌ریزد؛ Gecko در پیاده‌سازی‌های سازگار، Handshake را نیز Fragment و Pad می‌کند. هیچ‌کدام Hysteria2 را به TCP تبدیل نمی‌کنند. اگر UDP کاملاً مسدود باشد، فعال‌کردن Salamander یا Gecko مشکل را حل نمی‌کند.

CoreDeck در حال حاضر لینک Hysteria2 را Parse و Outbound مربوطه را در sing-box تولید می‌کند و Port Hopping را نیز دارد. حالت‌های Obfuscation باید بر اساس نسخه موتور اعتبارسنجی شوند. گزینه Gecko نباید برای موتوری که آن را پیاده‌سازی نکرده نمایش داده شود.

### ۳.۳ AmneziaWG

AmneziaWG شکل قابل‌مشاهده بسته‌های WireGuard را تغییر می‌دهد، اما پایه رمزنگاری WireGuard را حفظ می‌کند. این پروتکل رمزنگاری جدیدی نیست و ناشناس‌سازی ایجاد نمی‌کند. نسخه کلاینت و سرور باید سازگار باشند و پارامترهای Obfuscation باید دقیقاً با هم مطابقت داشته باشند.

خانواده نسخه‌ها تفاوت اساسی دارند:
- 1.x: بسته‌های Junk، Padding و تغییر نوع پیام؛
- 2.0: بسته‌های Decoy و بازه‌های متغیر برای Mimicry؛
- 3.x: محافظت Header، Padding محتوا و تغییر زمان‌بندی.

مستندات Amnezia نسخه 3.1 را پاسخی به شناسایی آماری و رفتاری جدید معرفی می‌کند. sing-box معمولی پیاده‌سازی AWG این فورک را ندارد. فورک sing-box-lx قابلیت AWG را در پیاده‌سازی WireGuard و پشت Build Tag به نام `with_awg` قرار داده است. اگر این Tag در باینری نباشد، کانفیگ باید با خطای روشن رد شود؛ هرگز نباید بی‌صدا به WireGuard عادی برگردد.

### ۳.۴ MASQUE یک خانواده پروتکل است

این مفاهیم باید جدا بمانند:
- **CONNECT-UDP (RFC 9298):** عبور دادن دیتاگرام UDP از طریق HTTP.
- **CONNECT-IP (RFC 9484):** انتقال بسته‌های IP از طریق HTTP و امکان ساخت تونل کامل IP.
- **HTTP CONNECT:** پراکسی معمول TCP است و به‌تنهایی MASQUE نیست.

حالت MASQUE در Cloudflare WARP از CONNECT-IP استفاده می‌کند. HTTP/3 روی QUIC/UDP اجرا می‌شود؛ HTTP/2 روی TCP/TLS است و وقتی UDP/QUIC در دسترس نیست می‌تواند مفید باشد. هر پروفایل MASQUE باید نوع CONNECT و نسخه HTTP را مشخص کند.

SNI نام سرور در TLS است، نه کلید جادویی دورزدن DPI. واردکردن دامنه‌ای نامرتبط می‌تواند اعتبارسنجی گواهی، Pinning یا مسیریابی سرویس را خراب کند. مقدار پیش‌فرض باید از موتور/ارائه‌دهنده گرفته شود و تغییر دستی فقط همراه اعتبارسنجی و هشدار مجاز باشد.

## ۴. WARP و MASQUE با معماری بومی CoreDeck
CoreDeck هیچ کلاینت مستقل VPN/Proxy مانند Aether، Lantern یا Psiphon را به‌عنوان Runtime یا Hop مدیریت نمی‌کند. موتور اجرا فقط Core انتخاب‌شده است؛ ثبت هویت، کشف Endpoint، بررسی اتصال، تصمیم‌گیری، ذخیره امن و مدیریت چرخه اتصال در خود CoreDeck پیاده‌سازی می‌شوند.

Builder برای MASQUE/WARP از Outbound فورک sing-box-lx استفاده می‌کند و تولید آن را به Runtime نسخه‌سنجی‌شده محدود می‌کند. مدیریت WARP در CoreDeck شامل ثبت دستگاه، تولید کلید P-256، اعتبارسنجی کلید عمومی Endpoint، دریافت Endpoint و آدرس‌های تونل، Refresh حساب، اعمال License و حذف دستگاه است. درخواست‌های API می‌توانند از SOCKS یک Instance یا Tor عبور کنند و پذیرش شرایط استفاده پیش‌نیاز ثبت است.

**محدودیت مهم API:** مسیر مصرف‌کنندهٔ WARP در `api.cloudflareclient.com/v0a4471` استفاده می‌شود. Cloudflare استفادهٔ این API برای WARP مصرف‌کننده را تأیید کرده، اما آن را به‌عنوان API عمومی پایدار با قرارداد نسخه‌دار منتشر نکرده است. این مسیر با API سازمانی Cloudflare Zero Trust یکی نیست و تغییرات سمت سرویس‌دهنده ممکن است Provisioning را بشکند.

**حفاظت کلید:** کلید AES-256-GCM حساب با کلید تصادفی ۲۵۶ بیتی محافظت می‌شود. کلید رمزنگاری روی Linux در Secret Service سیستم (از طریق `secret-tool`)، روی Windows با DPAPI کاربر و روی macOS در Keychain بومی با دسترسی `WhenUnlockedThisDeviceOnly` ذخیره می‌شود؛ فایل کلید خام کنار Ciphertext ساخته نمی‌شود و کلید macOS با iCloud Keychain همگام نمی‌شود. فایل حساب و شناسهٔ غیرمحرمانهٔ Keyring در پوشهٔ خصوصی با Permission محدود قرار دارند. اگر Secret Service/DPAPI/Keychain در دسترس نباشد، ثبت‌نام با خطا متوقف می‌شود و به فایل کلید محلی ناامن Fall back نمی‌کند.

- فایل حساب WARP و کلید آن در Backup معمولی وارد نمی‌شوند؛ انتقال پوشهٔ Portable به دستگاه/حساب سیستم‌عامل دیگر، Keyring را منتقل نمی‌کند و نیازمند ثبت دوباره است.
- پروفایل فقط نشانگر `warpManaged` نگه می‌دارد؛ اطلاعات محرمانه هنگام ساخت کانفیگ MASQUE به Builder تزریق می‌شوند.
- MASQUE H2/H3 و نوع تونل باید مطابق Schema نسخه دقیق sing-box-lx تولید و با همان باینری بررسی شوند.
- AmneziaWG و XHTTP نیز به نسخه و Build Tag سازگار sing-box-lx وابسته‌اند.
- هیچ سرویس مستقل Aether/Lantern/Psiphon یا SOCKS خارجی از این برنامه مدیریت نمی‌شود.



واردسازی فایل‌های WireGuard/AmneziaWG با پشتیبانی چند Peer و انتخاب صریح Standard، AWG 2.0 یا AWG 3.x انجام می‌شود. کلیدها، CIDR، Endpoint و فیلدهای ناسازگار قبل از ذخیره بررسی می‌شوند؛ DNS فایل به‌صورت هشدار اعلام می‌شود و باید در تنظیمات شبکهٔ Profile تعریف شود.

**نسخه‌های AmneziaWG:** تنظیمات AWG باید نسل `2.0` یا `3.x` را صریحاً مشخص کنند. AWG 1.x در Runtime فعلی پشتیبانی نمی‌شود و فیلدهای اختصاصی 3.x در پروفایل 2.0 رد می‌شوند. انتخاب sing-box-lx سراسری است؛ انتخاب Core جداگانه برای هر Instance هنوز در مدل داده تکمیل نشده است.

**انتخاب هوشمند مسیر:** Auto Select سرورهای سازگار را با Core همان Instance و از طریق Tunnel واقعی آزمایش می‌کند، پنج گزینهٔ برتر را دوباره می‌سنجد و بر اساس Latency، تاریخچهٔ موفقیت و Jitter رتبه‌بندی می‌کند. نتیجه به تفکیک Profile و Fingerprint شبکه ذخیره می‌شود. این نسخه هنوز Probe مستقل DNS/TLS/UDP، سنجش Throughput خودکار و Fallback خودکار پس از قطع اتصال را ندارد.
## ۵. هوشمندی اتصال متناسب با DPI

حالت خودکار باید یک فرایند تصمیم‌گیری محدود و قابل‌اندازه‌گیری باشد:
1. گزینه‌ها و Endpointهای موجود را جمع‌آوری کند.
2. Probeهای محدود و موازی با سقف درخواست برای هر Host و قابلیت Cancel اجرا کند.
3. Handshake واقعی تونل را آزمایش کند.
4. درخواست HTTP واقعی از داخل تونل ارسال و پاسخ را بررسی کند.
5. Latency، سرعت پایدار دانلود/آپلود، Packet Loss، Timeout و پایداری Reconnect را بسنجد.
6. فقط مسیرهای موفق را رتبه‌بندی کند و Protocol، Carrier از نوع TCP/UDP، نسخه HTTP، زمان تست و تاریخ آخرین بررسی را نشان دهد.
7. مسیر سالم قبلی را برای همان شبکه ذخیره کند، ولی بعد از تغییر شبکه دوباره اعتبارسنجی کند.
8. فقط به حالت سازگار Fallback کند. مثلاً H3 به H2 برای MASQUE منطقی است؛ اما Hysteria2 بدون انتخاب پروتکل/موتور دیگری به TCP تبدیل نمی‌شود.

زمان TCP Connect، تأخیر واقعی تونل نیست؛ Handshake موفق اثبات انتقال داده نیست؛ تست سرعت هم تضمین عملکرد آینده نیست.

## ۶. DNS و محافظت در برابر نشت

DNS Routing باید یک سیستم Policy مستقل باشد:
- اختصاص DNS به Rule بر اساس دامنه، پسوند، IP/CIDR، پروتکل و محدوده شبکه؛
- درخواست DNS مقصدهای Proxyشده باید از Tunnel/Detour موردنظر عبور کند؛
- DNS رمزگذاری‌شده فقط وقتی نمایش داده شود که Core انتخابی پشتیبانی کند؛
- جلوگیری از حلقه Bootstrap و تعریف Resolver امن برای شروع اتصال؛
- مشخص‌کردن رفتار IPv4 و IPv6.

محافظت در برابر نشت باید این موارد را آزمایش و کنترل کند:
- خروج IPv4 از مسیر مستقیم؛
- خروج IPv6 از مسیر مستقیم، به‌خصوص وقتی تونل فقط IPv4 دارد؛
- نشت DNS از Interface فیزیکی؛
- ترافیک هنگام Startup، Reconnect و Shutdown؛
- پاک‌سازی Route و Firewall بعد از Crash یا خاتمه اجباری.

Kill Switch به چرخه عمر و Rollback صریح نیاز دارد. اگر تونل شروع نشد، Route و Firewall قبلی باید برگردند؛ در Strict Mode برنامه باید Fail Closed کند و بی‌صدا به اینترنت مستقیم برنگردد.

## ۷. Proxy در برابر Global TUN

این دو حالت یکسان نیستند:
- **Proxy:** فقط برنامه‌هایی که از SOCKS/HTTP محلی CoreDeck استفاده می‌کنند از Instance عبور می‌کنند.
- **Global TUN:** سیستم‌عامل ترافیک IP انتخاب‌شده یا همه ترافیک را از یک TUN عبور می‌دهد.

WireGuard فعلی CoreDeck یک Endpoint در فضای کاربر است و TUN سراسری نیست. Global TUN به سرویس شبکه اختصاصی Linux برای ساخت Interface، Route، Policy Routing، DNS، Firewall/nftables و Rollback نیاز دارد. در هر لحظه فقط یک Instance از CoreDeck می‌تواند مالک Global TUN باشد. سایر Instanceها در Proxy Mode باقی می‌مانند و در صورت معتبر بودن گراف Routing می‌توانند Hop زنجیره شوند.

رابط کاربری باید وضعیت «Proxy فعال»، «TUN فعال»، «Default Route تغییر کرده» و «DNS محافظت شده» را جدا نشان دهد. تغییر رنگ دکمه به‌تنهایی اثبات اتصال نیست.

## ۸. معماری پیشنهادی CoreDeck

- مدل دامنه و Parser از موتور مستقل بماند.
- برای هر باینری، Capability نسخه‌دار شامل نام Core، نسخه، Build Tag، پروتکل‌ها، Transportها، Security Modeها و Featureها نگهداری شود.
- Provider جداگانه sing-box-lx در Core Manager اضافه شود؛ Checksum انتشار رسمی بررسی و کانفیگ با Checker بومی همان باینری اعتبارسنجی شود.
- مدیریت هویت WARP، کشف Endpoint، بررسی Data Plane و انتخاب اتصال به‌صورت بومی در CoreDeck پیاده‌سازی شود.
- مدل‌های مستقل WARP/MASQUE و AWG اضافه شوند و فیلدهای ناشناخته هنگام Import/Export حفظ شوند.
- Adapter فعلی Xray برای ویژگی‌های اختصاصی Xray مانند REALITY/XHTTP باقی بماند.
- Global TUN یک مالک انحصاری و سرویس مستقل با مدیریت مجوز و Rollback داشته باشد.
- منطق DNS، Routing و Leak Diagnostics در C++ باشد؛ QML فقط وضعیت را نمایش دهد و انتخاب کاربر را ارسال کند.

## ۹. معیار تکمیل قابلیت

- تست Round-trip برای Import/Export هر فرمت URI و Config؛
- عبور کانفیگ تولیدشده از Checker بومی همان Core نصب‌شده؛
- خطای واضح برای Build Tag مفقود و نسخه ناسازگار؛
- تعریف تست Integration با ترافیک واقعی؛ اجرای تست‌ها فقط با درخواست صریح و بدون ادعای موفقیت بدون خروجی؛
- Permission محدود برای فایل Identity و حذف Secret از Log؛
- Bind روی Loopback مگر اینکه کاربر اشتراک‌گذاری احراز هویت‌شده را فعال کند؛
- تست نشت DNS/IPv4/IPv6 در Startup، Reconnect، Failure و Shutdown؛
- جلوگیری از فعال‌شدن هم‌زمان دو Global TUN و Rollback در انتقال ناموفق؛
- راهنمای کامل چهارزبانه شامل تنظیمات، سازگاری، امنیت و عیب‌یابی.

## ۱۰. منابع اصلی

- [L×Box](https://github.com/Leadaxe/LxBox)، [فهرست پروتکل‌ها](https://github.com/Leadaxe/LxBox/blob/main/docs/PROTOCOLS.md)، [مستند هسته](https://github.com/Leadaxe/LxBox/blob/main/docs/KERNEL.md)
- [sing-box-lx](https://github.com/Leadaxe/sing-box-lx) و [شرح فنی AmneziaWG](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/amneziawg-explained.md)
- [مستند رسمی AmneziaWG](https://docs.amnezia.org/documentation/amnezia-wg/)
- [مستند Hysteria 2](https://www.hy2.io/docs/advanced/Full-Client-Config/)
- [مستند Outbound در sing-box](https://sing-box.sagernet.org/en/docs/configuration/outbound/)
- [RFC 9298 — CONNECT-UDP](https://www.rfc-editor.org/rfc/rfc9298)
- [RFC 9484 — CONNECT-IP](https://www.rfc-editor.org/rfc/rfc9484)
- [حالت‌های Cloudflare WARP](https://developers.cloudflare.com/warp-client/warp-modes/)
- [تحقیق OONI درباره روسیه](https://ooni.org/post/2024-russia-report/)
- [تحقیق USENIX Security 2025 درباره QUIC در چین](https://www.usenix.org/conference/usenixsecurity25/presentation/zohaib)
- [تحقیق دانشگاه پادربورن درباره SNI و QUIC در چین](https://upb-syssec.github.io/blog/2025/quic-china/)
- [گزارش OONI درباره مسدودسازی در چین](https://ooni.org/post/2023-china-blocks-ooni/)
- [گزارش چندذی‌نفعی OONI درباره خاموشی و مسدودسازی اینترنت ایران در سال ۲۰۲۲](https://ooni.org/documents/OONI-Iran-multi-stakeholder-report.pdf)
- [پژوهش IEEE S&P 2025 درباره سانسور SNI در لایه TLS در چین و ایران](https://censorbib-papers.t3.tigrisfiles.io/Niere2025a.pdf)
