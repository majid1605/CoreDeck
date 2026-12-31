# وضعیت CoreDeck — 2026-12-31

## مخزن و مرجع وضعیت
- Repository: https://github.com/majid1605/CoreDeck
- Branch فعال: `master`؛ هیچ Branch دیگری ساخته نشود.
- آخرین Commit در master پیش از اصلاح مستندات این دور: `46d2193eb2f0760e8616962a77369d71d1526a62`.
- Backlog و معیارهای پذیرش: [docs/PROJECT_AUDIT_AND_PRIORITY.md](docs/PROJECT_AUDIT_AND_PRIORITY.md).
- جزئیات شبکه و وضعیت P1: [docs/networking/TASKS.md](docs/networking/TASKS.md).

## معماری قطعی
- رابط کاربری Qt Quick/QML؛ بدون Qt Widgets.
- Coreهای اجرایی: Xray، sing-box/sing-box-lx و Tor؛ Concord در مسیر پروفایل Clash.
- Lantern، Psiphon، Aether و کلاینت‌های مستقل مشابه Runtime یا Chain Hop نیستند.
- مدیریت اتصال، WARP Identity، کشف Endpoint، تست، انتخاب مسیر، DNS، Route، TUN و Kill Switch در خود CoreDeck پیاده‌سازی می‌شوند.
- قابلیت‌های Fork فقط پس از تطبیق نسخه و Build Tag باینری فعال می‌شوند.

## P0 — وضعیت پیاده‌سازی در سورس
- [x] انتخاب sing-box-lx در نبود باینری Fail-Closed است و به upstream sing-box Fall back نمی‌کند.
- [x] Capabilityهای اختصاصی sing-box-lx از upstream جدا و به Runtime تأییدشده وابسته شده‌اند؛ گزینهٔ XHTTP در UI دیگر Concord را به‌اشتباه Core سازگار فرض نمی‌کند.
- [x] اعتبارسنجی ساختاری از Validation بومی Core جداست؛ پیش از Start، executable انتخاب‌شده کانفیگ را بررسی می‌کند.
- [x] ایجاد/ویرایش Instance پیش از ذخیره، Server/Chain را با Builder همان Core اعتبارسنجی و Dependency Graph را بررسی می‌کند.
- [x] حذف/تغییر مسیر Instance در صورت باقی‌ماندن وابستگی نامعتبر رد می‌شود؛ در Crash/Exit بالادست، در صورت غیرقابل‌حل بودن Graph، Processهای دیگر نیز متوقف می‌شوند تا مسیر معیوب فعال نماند.
- [~] حفاظت Secretها: فقط هویت WARP با Linux Secret Service، Windows DPAPI و macOS Keychain رمزنگاری می‌شود (src/runtime/warp_manager.cpp). اعتبارنامه‌های سرور — UUID، پسورد، کلید خصوصی WireGuard و رمز Shadowsocks — در ستون settings_json دیتابیس و در config.json تولیدی هر Instance به‌صورت متن ساده ذخیره می‌شوند. رمزنگاری آن‌ها کار باقی‌مانده است و در این دور انجام می‌شود (ITEM 2).

## P1 — وضعیت پیاده‌سازی در سورس
- [x] sing-box-lx به نسخهٔ `1.14.9-lx.56` Pin شده و نصب از Release Tag دقیق انجام می‌شود.
- [~] WARP registration/refresh/remove و ذخیره امن کلید در Linux/Windows/macOS پیاده‌سازی شده؛ API مصرف‌کننده قرارداد پایدار عمومی ندارد.
- [~] MASQUE H2/H3، اعتبارسنجی P-256/IP Prefix و native Core validation پیاده‌سازی شده؛ Data Plane واقعی روی شبکه‌های هدف باید تأیید شود.
- [~] XHTTP و REALITY hybrid key-share به Build Tagهای واقعی sing-box-lx وابسته‌اند؛ ماتریس نسخه‌ای Xray و تست سرور واقعی باقی است.
- [~] AmneziaWG 2.0/3.x با کنترل فیلدهای ناسازگار پیاده‌سازی شده؛ Import فایل `.conf` و تست سرور واقعی باقی است.
- [~] Auto Select سرورهای سازگار را با Tunnel واقعی Probe می‌کند، با هم‌زمانی محدود، قابلیت Cancel، آزمون مجدد پنج گزینهٔ برتر، Throughput برای سه گزینهٔ برتر، Reliability/Jitter scoring و Last-known-good به تفکیک Network fingerprint.
- [~] Tor Bridge/Smart Connect/Control/Chain در سورس وجود دارند؛ پذیرش زنده روی شبکه هدف باقی است.
- [~] HTTP Data Plane برای کل Chain وجود دارد؛ گزارش مستقل هر Hop و پذیرش زنده باقی است.

## آخرین دور — کلید WARP هر Instance و سخت‌سازی امنیتی
- [x] کلید Cloudflare WARP به‌صورت per-Instance. هر Instance مستقل بین «همه‌ی ترافیک از هویت WARP» و «اتصال مستقیم» جابه‌جا می‌شود. فعال‌سازی، رکورد مدیریت‌شده‌ی WARP را به‌عنوان Hop ورودی مسیر می‌گذارد، پس ترتیب واقعی ترافیک این است: CoreDeck → WARP → سرورهای خود آن Instance → اینترنت. سیاست Fail-Closed است و در نبود هسته‌ی sing-box، دستگاه ثبت‌شده‌ی WARP، ران‌تایم تأییدشده‌ی sing-box-lx، کانفیگ تولیدی یا پروفایل منتسب، تغییر رد می‌شود. (src/application/instance_warp_policy.h)
- [x] سیاست ضد-SSRF اشتراک: بازه‌های خصوصی، CGNAT، unspecified، multicast/broadcast و IPv4-mapped IPv6 بسته شدند؛ مقصد هر redirect دوباره اعتبارسنجی می‌شود و http ساده فقط با opt-in صریح پذیرفته می‌شود. (src/core/subscription_fetch_policy.h)
- [x] اعتبارسنجی هویت گواهی TLS در اسکنر WebTunnel؛ فقط HostNameMismatch تحمل می‌شود و نتیجه با certificateVerified گزارش می‌گردد.
- [x] نصب هسته از Thread اصلی به QtConcurrent منتقل شد؛ دیگر رابط کاربری در حین دانلود منجمد نمی‌شود.
- [x] CI دو-پلتفرمی (Linux + Windows) با artifact و لاگ تست.
- [ ] رمزنگاری settings_json — در همین دور انجام می‌شود
- [ ] انتقال منطق دامنه از QML به C++ — دور بعد

## حفاظت و هوشمندی اتصال
- Auto Select سقف پیش‌فرض ۵۰ Candidate، سقف قابل تنظیم ۱۰۰ و concurrency پیش‌فرض ۲ دارد.
- پنج گزینهٔ برتر پس از مرحلهٔ اول دوباره Probe می‌شوند؛ لغو، Probe جدید را متوقف می‌کند و اجازه می‌دهد Probeهای فعال پایان/Timeout شوند.
- Network fingerprint از نام Interface و آدرس‌های فعال Hash می‌شود؛ آدرس خام ذخیره نمی‌شود. تغییر شبکه در میانهٔ Probe باعث عدم اعمال نتیجه می‌شود.
- Last-known-good به تفکیک Profile و Network fingerprint ذخیره می‌شود.
- Throughput محدود در Auto Select اضافه شد؛ DNS/TLS/UDP probe مستقل، packet-loss واقعی و Recovery خودکار بعد از قطع هنوز کامل نیست.

## P2 — پیشرفت DNS Policy
- [~] مدل ساختاری DNS، ترجمهٔ جداگانه Xray/sing-box، اعتبارسنجی در Repository/Controller/Builder و preset DoH با bootstrap اضافه شد.
- [x] جلوگیری از DNS resolver cycle و الزام bootstrap مستقیم با IP literal برای endpointهای hostname در sing-box.
- [x] فیلدهای ناسازگار Core به‌صورت خطای صریح رد می‌شوند؛ گزینه‌های Xray بی‌صدا حذف نمی‌شوند.
- تست‌های واحد نوشته شده‌اند اما اجرا نشده‌اند؛ اعتبارسنجی Native Core و DNS leak test باقی است.
- مشخصات: [docs/networking/DNS_POLICY.md](docs/networking/DNS_POLICY.md).

## تأیید و محدودیت اجرا
- Workflowهای CI برای Linux و Windows پیکربندی شده‌اند؛ وضعیت اجرای هر Commit باید در GitHub Actions بررسی شود. تا وقتی اجرای مربوط به HEAD با نتیجهٔ موفق ثبت نشده، Build و تست آن Commit تأییدشده محسوب نمی‌شوند.
- اجرای واقعی WARP/MASQUE، XHTTP، REALITY، AWG، Tor Bridge و Chain روی شبکه هدف تأیید نشده است.
- Global TUN، Kill Switch و DNS leak protection هنوز در P2 باقی هستند.
- هیچ Binary، Core یا Build Artifact وارد Git نشده است.

## محدودیت‌های توسعه
- فقط روی `master`؛ Branch جدید نساز.
- تست‌ها باید پیش از تحویل اجرا و نتیجهٔ واقعی آن‌ها گزارش شود.
- Build و CI باید واقعاً موفق شوند؛ ادعای موفقیت بدون نتیجهٔ اجرا ممنوع است.
- هیچ قابلیت ناقص یا صرفاً نمایشی Done اعلام نشود.
