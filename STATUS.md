# وضعیت CoreDeck — 2026-12-19

## وضعیت ممیزی
- مخزن مرجع: https://github.com/majid1605/CoreDeck
- شاخه فعال: `master`؛ شاخهٔ دیگری ایجاد نشود.
- Commit مبنای آخرین ممیزی: `c800ff9f430dc9bf68dc7aa2636a209822710cfd`.
- گزارش ممیزی و Backlog اولویت‌دار: [docs/PROJECT_AUDIT_AND_PRIORITY.md](docs/PROJECT_AUDIT_AND_PRIORITY.md).
- این فایل فقط خلاصهٔ وضعیت است؛ ترتیب اجرای کارها در سند ممیزی/اولویت‌ها قرار دارد.

## معماری قطعی
- رابط کاربری Qt Quick/QML؛ بدون Qt Widgets.
- Coreهای اجرایی: Xray، sing-box/sing-box-lx، Tor به‌عنوان سرویس مستقل، و Concord در مسیر پروفایل Clash.
- Lantern، Psiphon، Aether و کلاینت‌های مستقل مشابه Runtime یا Chain Hop نخواهند بود.
- مدیریت اتصال، کشف Endpoint، تست، تصمیم‌گیری، Fallback، WARP identity، DNS، Route، TUN و Kill Switch باید در خود CoreDeck پیاده‌سازی شوند.
- فقط Core انتخاب‌شده داده را اجرا می‌کند؛ UI نباید قابلیت‌های یک Fork را به Core عمومی نسبت دهد.

## قابلیت‌هایی که در سورس فعلی مشاهده شدند
- Instanceهای مستقل، Profile/Server/Subscription، Import/Export و Proxy Chain.
- Adapter/Builder برای Xray و sing-box و اعتبارسنجی بومی کانفیگ با executable انتخاب‌شده پیش از بازکردن Listener.
- Core Manager برای Xray، sing-box، sing-box-lx و Tor؛ Concord با مسیر اجرایی دستی.
- مسیرهای Builder وابسته به sing-box-lx برای MASQUE/WARP، XHTTP و پارامترهای AmneziaWG.
- Tor Service جدا با مدیریت Bridge/Transport، Control Port، Smart Connect و SOCKS/HTTP.
- تست TCP، تست واقعی تونل HTTP از مسیر Instance، تست سرعت و تاریخچهٔ تست‌ها.
- SQLite، Backup/Restore و ساختار Portable.

## یافته‌های مهم ممیزی
1. انتخاب sing-box-lx در `SingBoxAdapter::findExecutable()` در صورت نبود باینری LX می‌تواند به sing-box رسمی Fall back کند؛ باید Fail-Closed شود.
2. Registry قابلیت‌های MASQUE، AmneziaWG و XHTTP را در Capability عمومی sing-box فهرست می‌کند؛ UI باید به نسخه/Build Tag واقعی Runtime وابسته شود.
3. WARP identity provisioning در CoreDeck وجود ندارد؛ Builder کلید/IP از قبل موجود می‌خواهد و اعتبارسنجی کلید هنوز فقط Base64 decode اولیه است.
4. نسخهٔ sing-box-lx به‌صورت پویا از latest گرفته می‌شود و ماتریس نسخه/Schema/Build Tag تثبیت نشده است.
5. Rollback وابستگی `libcronet.dll` در نصب Windows sing-box-lx نیازمند بازبینی و تست است.
6. ApplicationController و App.qml هنوز مسئولیت‌های زیادی دارند و به Refactor تدریجی نیاز است.
7. راهنماهای شبکهٔ چهارزبانه با تصمیم CoreDeck-native همسو شدند؛ بررسی نهایی تمام مستندات هنوز در Backlog قرار دارد.

## وضعیت تأیید
- هیچ Build، Test یا CI در این ممیزی اجرا نشده است.
- تست‌های موجود/جدید صرفاً از روی سورس بررسی شده‌اند؛ نتیجهٔ اجرا ادعا نمی‌شود.
- اجرای واقعی Portable روی Arch Linux + Hyprland، تست زندهٔ Tor/Chain، تست Data Plane، Leak و UI بصری هنوز تأیید نشده است.
- هیچ‌یک از قابلیت‌های جدید ضدسانسور تا زمان تست با Core واقعی و شبکهٔ واقعی، تضمین عبور از فیلترینگ محسوب نمی‌شود.

## محدودیت‌های توسعه
- فقط روی `master` کار شود؛ Branch جدید ساخته نشود.
- تست نوشته شود، اما بدون درخواست صریح اجرا نشود.
- CI فعال یا اجرا نشود.
- Build فقط تک‌پردازشی و با سقف سخت حافظهٔ ۴ GiB مجاز است.
- Build artifact، Core binary و بستهٔ Portable وارد Git نشوند.
