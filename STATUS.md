# وضعیت CoreDeck — 2026-12-19

## مخزن و مرجع وضعیت
- Repository: https://github.com/majid1605/CoreDeck
- Branch فعال: `master`؛ هیچ Branch دیگری ساخته نشود.
- آخرین Commit کد در این دور: `5f88c67bf5991ba0a510c6bc530d799b54c106ca`؛ گزارش و مستندات نیز پس از آن به‌روزرسانی شده‌اند.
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
- [~] حفاظت Secretها: Linux Secret Service و Windows DPAPI؛ Keychain بومی macOS هنوز پیاده‌سازی نشده است.

## P1 — وضعیت پیاده‌سازی در سورس
- [x] sing-box-lx به نسخهٔ `1.14.9-lx.56` Pin شده و نصب از Release Tag دقیق انجام می‌شود.
- [~] WARP registration/refresh/remove در CoreDeck پیاده‌سازی شده؛ API مصرف‌کننده قرارداد پایدار عمومی ندارد و macOS Keychain باقی است.
- [~] MASQUE H2/H3، اعتبارسنجی P-256/IP Prefix و native Core validation پیاده‌سازی شده؛ Data Plane واقعی روی شبکه‌های هدف باید تأیید شود.
- [~] XHTTP و REALITY hybrid key-share به Build Tagهای واقعی sing-box-lx وابسته‌اند؛ ماتریس نسخه‌ای Xray و تست سرور واقعی باقی است.
- [~] AmneziaWG 2.0/3.x با کنترل فیلدهای ناسازگار پیاده‌سازی شده؛ Import فایل `.conf` و تست سرور واقعی باقی است.
- [~] Auto Select سرورهای سازگار را با Tunnel واقعی Probe می‌کند، با هم‌زمانی محدود، قابلیت Cancel، آزمون مجدد پنج گزینهٔ برتر، Reliability/Jitter scoring و Last-known-good به تفکیک Network fingerprint.
- [~] Tor Bridge/Smart Connect/Control/Chain در سورس وجود دارند؛ پذیرش زنده روی شبکه هدف باقی است.
- [~] HTTP Data Plane برای کل Chain وجود دارد؛ گزارش مستقل هر Hop و پذیرش زنده باقی است.

## حفاظت و هوشمندی اتصال
- Auto Select سقف پیش‌فرض ۵۰ Candidate، سقف قابل تنظیم ۱۰۰ و concurrency پیش‌فرض ۲ دارد.
- پنج گزینهٔ برتر پس از مرحلهٔ اول دوباره Probe می‌شوند؛ لغو، Probe جدید را متوقف می‌کند و اجازه می‌دهد Probeهای فعال پایان/Timeout شوند.
- Network fingerprint از نام Interface و آدرس‌های فعال Hash می‌شود؛ آدرس خام ذخیره نمی‌شود. تغییر شبکه در میانهٔ Probe باعث عدم اعمال نتیجه می‌شود.
- Last-known-good به تفکیک Profile و Network fingerprint ذخیره می‌شود.
- DNS/TLS/UDP probe مستقل، Throughput خودکار و Recovery خودکار بعد از قطع هنوز کامل نیست.

## تأیید و محدودیت اجرا
- هیچ Build، Test یا CI در این دور اجرا نشده است.
- تست‌های واحد/Controller مرتبط نوشته یا به‌روز شده‌اند؛ نتیجهٔ اجرا ادعا نمی‌شود.
- اجرای واقعی WARP/MASQUE، XHTTP، REALITY، AWG، Tor Bridge و Chain روی شبکه هدف تأیید نشده است.
- Global TUN، Kill Switch و DNS leak protection هنوز در P2 باقی هستند.
- هیچ Binary، Core یا Build Artifact وارد Git نشده است.

## محدودیت‌های توسعه
- فقط روی `master`؛ Branch جدید نساز.
- تست‌ها را می‌توان نوشت، اما بدون درخواست صریح اجرا نکن.
- CI فعال یا اجرا نشود.
- Build فقط تک‌پردازشی و با سقف سخت حافظهٔ ۴ GiB مجاز است.
- هیچ قابلیت ناقص یا صرفاً نمایشی Done اعلام نشود.
