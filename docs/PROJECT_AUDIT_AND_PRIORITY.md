# ممیزی وضعیت و فهرست اولویت‌دار CoreDeck

تاریخ ممیزی: 2026-12-19  
شاخه: `master`  
Commit مبنای ممیزی: `36bc19bffd9fa0ee3127723030e85fba461d525d`

این سند، نقشهٔ اجرایی اولویت‌دار پروژه است. وضعیت کد با فایل‌های واقعی مخزن تطبیق داده شده؛ وجود کد یا تست به‌تنهایی به معنی تأیید اجرای واقعی نیست.

## 1. تصمیم‌های معماری قطعی

- CoreDeck فقط از Coreهای اجرایی پشتیبانی‌شده استفاده می‌کند: Xray، sing-box/sing-box-lx، Tor و Concord در محدودهٔ کاربرد فعلی.
- Lantern، Psiphon، Aether و کلاینت‌های مستقل مشابه، Runtime، سرویس تحت مدیریت یا Chain Hop نخواهند بود.
- تمام مدیریت اتصال، کشف Endpoint، تست، انتخاب روش، Fallback، ذخیرهٔ هویت، DNS، Route، TUN و Kill Switch باید در خود CoreDeck پیاده‌سازی شود.
- QML فقط Presentation و دریافت ورودی کاربر است؛ منطق دامنه، شبکه و Persistence در C++ و لایه‌های مربوط قرار می‌گیرد.
- هیچ قابلیت اختصاصی یک Fork نباید صرفاً بر اساس نام sing-box فعال شود؛ نسخه و Build Tag باینری انتخاب‌شده مرجع قابلیت واقعی است.
- هیچ تست، Build یا CI در این ممیزی اجرا نشده است. مواردی که به اجرای واقعی نیاز دارند «تأییدنشده» باقی می‌مانند.

## 2. نتیجهٔ ممیزی کد فعلی

### 2.1 مواردی که در سورس تأیید شدند

- Xray و sing-box برای Instanceها مسیر Process مستقل و پیکربندی مستقل دارند.
- Tor به‌صورت سرویس جداگانه مدیریت می‌شود و در مسیر عادی Instance قابل حذف/ساخت نیست.
- CoreDeck پیش از بازکردن Listener، باینری انتخاب‌شده را برای اعتبارسنجی کانفیگ اجرا می‌کند: Xray با `run -test -config`، sing-box با `check -c` و Concord با فرمان Test خودش؛ Timeout مسیر فعلی ۱۵ ثانیه است.
- `SingBoxAdapter::validateConfig()` فقط اعتبارسنجی ساختاری JSON است. اعتبارسنجی بومی Core در مسیر Start داخل `ApplicationController` انجام می‌شود. این دو لایه نباید در مستندات با هم اشتباه گرفته شوند.
- Core Manager برای Xray و sing-box رسمی Provider جداگانه دارد و برای sing-box-lx نیز نصب نسخهٔ Stable، بررسی Digest منتشرشده، استخراج مرحله‌ای، Version Probe و جایگزینی با Backup پیاده‌سازی شده است.
- Builder فعلی مسیرهای محدود MASQUE/WARP، XHTTP و پارامترهای AmneziaWG را اضافه کرده و تولید آن‌ها را با تنظیم `cores/useSingBoxLx` محدود می‌کند.
- CoreDeck دارای Parser/Builder، مدیریت Profile/Server/Subscription، زنجیرهٔ چندمرحله‌ای، وابستگی SOCKS به Instance/Tor، Backup/Restore، تست TCP، تست تونل HTTP و آمار ترافیک است.
- برای Tor، صفحه و سرویس جدا، تنظیمات Bridge/Transport، اسکنر، Control Port و بررسی خروجی پیاده‌سازی شده‌اند؛ کارکرد زندهٔ همهٔ این مسیرها روی شبکهٔ واقعی هنوز تأیید نشده است.

### 2.2 ریسک‌های باقی‌مانده پس از اصلاحات

1. **API ثبت WARP مصرف‌کننده قرارداد پایدار عمومی ندارد — اولویت P1.**  
   Provisioning در CoreDeck پیاده‌سازی شده، اما از `api.cloudflareclient.com/v0a4471` استفاده می‌کند. این API نسخه‌بندی و تضمین سازگاری عمومی ندارد؛ تغییر سمت Cloudflare می‌تواند ثبت/Refresh را مختل کند. این API با Cloudflare One/Zero Trust متفاوت است.

3. **Connection Intelligence هنوز تمام لایه‌های تشخیصی را ندارد — اولویت P1.**  
   Auto Select تونل واقعی را آزمایش می‌کند، پنج گزینهٔ برتر را دوباره Probe می‌کند و اکنون برای سه گزینهٔ برتر آزمون Throughput محدود اجرا می‌کند؛ Reliability/Jitter و Last-known-good شبکه نیز لحاظ می‌شوند. Probe مستقل DNS/TLS/UDP، packet-loss واقعی و Recovery خودکار بعد از قطع هنوز باقی است.

4. **پذیرش AmneziaWG — اولویت P1.**  
   Builder، Editor و Import فایل `.conf` برای AWG 2.0/3.x با انتخاب نسل، چند Peer، اعتبارسنجی کلید/CIDR/Endpoint و ذخیره اتمیک در سورس وجود دارند. پذیرش با سرور واقعی و ماتریس کامل تمام فیلدهای vendor باقی است. AWG 1.x در Runtime فعلی پشتیبانی نمی‌شود.

5. **پذیرش زندهٔ Chain هنوز لازم است — اولویت P1.**  
   تست TCP/Real/Speed برای هر Hop و کل Chain در `ChainDialog.qml` وجود دارد و HTTP Data Plane برای مسیر کامل اجرا می‌شود؛ اما نتیجهٔ زنده روی شبکه هدف و رفتار Crash هر Hop باید تأیید شود.

6. **انتخاب sing-box-lx سراسری است — اولویت P2.**  
   `cores/useSingBoxLx` برای کل برنامه اعمال می‌شود، نه برای هر Instance. باید انتخاب Runtime هر Instance از تنظیم پیش‌فرض برنامه جدا شود.

7. **ApplicationController هنوز بیش از حد بزرگ است — اولویت P2.**  
   فایل `application_controller.cpp` و Header همچنان مسئولیت‌های زیادی دارند. Refactor باید تدریجی و با API سازگار QML انجام شود.

8. **QML هنوز داده‌سازی و منطق Presentation سنگین دارد — اولویت P2.**  
   `App.qml` مدل‌های نمایشی Instance/Tor/Server را تبدیل و Map می‌کند. وضعیت دقیق N+1 و بازسازی‌های پرتکرار باید با Profiling تأیید شود.

### 2.3 مواردی که فقط با اجرای واقعی قابل تأییدند

- ایجاد، ویرایش، حذف و Duplicate کردن Instance، به‌ویژه Confirm در New Instance، روی Arch Linux + Hyprland.
- اجرای واقعی Xray، sing-box و sing-box-lx با ترکیب‌های XHTTP، REALITY hybrid key-share، MASQUE H2/H3 و AmneziaWG.
- ثبت/Refresh واقعی WARP، خروجی IPv4/IPv6 و دسترسی از شبکه‌های محدود.
- Bootstrap کامل Tor با هر Pluggable Transport نصب‌شده، Exit IP، New Identity و Chain وابسته.
- صحت Data Plane برای هر Hop و کل Chain در سناریوهای Instance-to-Instance و Tor-to-Instance.
- نشت DNS/IPv4/IPv6، رفتار Crash/Restart، Kill Switch و Global TUN؛ این بخش‌های P2 هنوز پیاده‌سازی کامل نشده‌اند.
- صحت Backup/Restore و Portable روی چند سیستم‌عامل/حساب؛ فایل WARP عمداً در Backup عادی نیست.
- UI در ابعاد مختلف، High-DPI، RTL، همهٔ ترجمه‌ها و هر دو تم.
- مصرف RAM/CPU، تعداد زیاد Instance/Profile/Server و پایداری طولانی‌مدت.
- ساخت و اجرای Portable نهایی روی سیستم هدف.


## 3. برنامهٔ پیاده‌سازی بر اساس اولویت

> **وضعیت این دور:** P0-01 تا P0-06 در سورس پیاده‌سازی شده‌اند؛ تست‌ها نوشته/به‌روز شده‌اند اما اجرا نشده‌اند. P1 از نظر کد عمدتاً پیاده‌سازی شده، ولی چند مورد وابسته به قرارداد بیرونی یا پذیرش واقعی شبکه هنوز باز است. P2-01 وارد پیاده‌سازی شده است. هیچ Build/Test/CI اجرا نشده است.

## P0 — موانع صحت و جلوگیری از رفتار ناامن

این مرحله پیش از افزودن قابلیت جدید باید تکمیل شود.

- [x] P0-01 — Fail-Closed کردن انتخاب sing-box-lx.
  - اگر LX انتخاب شده ولی executable معتبر پیدا نشد، هیچ fallback به sing-box رسمی انجام نشود.
  - مسیرهای تنظیم‌شده، Environment Override و Managed Path به‌صورت صریح و قابل‌ردیابی بررسی شوند.
  - پیام خطا نام Runtime انتخاب‌شده را مشخص کند.
  - تست برای LX نصب‌شده، مسیر سفارشی نامعتبر، فایل حذف‌شده و انتخاب Runtime معمولی نوشته شود.

- [x] P0-02 — اصلاح مدل Capability بر اساس Runtime واقعی (برای sing-box-lx نسخه/Build Tag دقیق بررسی می‌شود؛ Capabilityهای Fork از upstream جدا هستند).
  - تفکیک قابلیت‌های upstream sing-box و sing-box-lx.
  - تشخیص Version و Build Tag از باینری فعال.
  - پروتکل/Transport/Feature ناسازگار در UI قابل انتخاب نباشد.
  - Builder همچنان اعتبارسنجی نهایی را انجام دهد و هیچ fallback خاموشی وجود نداشته باشد.
  - تست Registry برای هر دو Runtime و نسخه/Build Tag فاقد قابلیت نوشته شود.

- [x] P0-03 — یکپارچه‌سازی مسیر Validation.
  - Validation ساختاری JSON از Validation بومی Core جدا و نام‌گذاری شود.
  - همهٔ مسیرهای Start، Import، Config Editor و Save رفتار یکسان و پیام خطای دقیق داشته باشند.
  - تست انتخاب آرگومان صحیح برای Xray، sing-box، sing-box-lx و Concord نوشته شود.
  - خطا، Timeout، نبود باینری و لغو Validation پوشش داده شوند.

- [x] P0-04 — اعتبارسنجی چرخه ایجاد/ویرایش/حذف Instance و مسیر انتخاب Core/Server.
  - Migration 6: سطح Log هر Instance در SQLite ذخیره و پس از Restart بازیابی می‌شود؛ مقادیر خارج از محدوده رد می‌شوند. تست Repository برای Restart و Migration قدیمی اضافه شده است (هنوز اجرا نشده).
  - مسیر Confirm در NewInstanceDialog تا Repository و Registry بررسی شود.
  - شکست ذخیره نباید Dialog را بی‌دلیل ببندد یا دادهٔ نیمه‌کاره بسازد.
  - پورت‌ها، Profile، Server، Core و Auto-start باید اتمیک و قابل بازگشت ذخیره شوند.
  - تست‌های واحد/Repository/Controller نوشته شوند.

- [x] P0-05 — تثبیت Chain و Dependency Graph و توقف Fail-Closed.
  - هر Instance یا Tor Hop باید قبل از وابسته Start شود.
  - چرخه، Hop غیرفعال/حذف‌شده و وابستگی نامعتبر رد شود.
  - Stop/Crash وابستگی نباید باعث Direct fallback شود.
  - Start All/Stop All و Restart باید ترتیب Dependency را رعایت کنند.
  - تست‌های زنجیرهٔ چند Core و Instance-to-Instance نوشته شوند.

- [x] P0-06 — حفاظت Secretها با Linux Secret Service، Windows DPAPI و macOS Keychain پیاده‌سازی شده است.
  - Private Key، Password، WARP Identity، Control Cookie و API Secret در Log/Export عادی ظاهر نشوند.
  - فایل‌های حساس با Permission محدود ایجاد شوند.
  - Backup/Restore رفتار مشخص و مستند برای Secretها داشته باشد.
  - تست Redaction و Permission نوشته شود.

## P1 — تکمیل موتورهای اتصال و ضدسانسور بومی

- [x] P1-01 — Pin کردن نسخهٔ sing-box-lx و ماتریس سازگاری پایه.
  - نسخهٔ Stable تأییدشده برای هر سیستم‌عامل/معماری مشخص شود.
  - Release asset، Digest، منبع، نسخه و Build Tag در Metadata نصب ثبت شود.
  - ارتقا و Rollback، از جمله تمام وابستگی‌های Windows، اتمیک باشد.
  - نسخهٔ جدید تا زمان تأیید Schema جایگزین نسخهٔ پشتیبانی‌شده نشود.

- [~] P1-02 — Provisioning هویت WARP و ذخیره امن کلید در Linux/Windows/macOS پیاده‌سازی شده؛ API مصرف‌کننده پایدار/نسخه‌دار نیست.
  - بررسی مستندات/پروتکل ثبت، شرایط استفاده و چرخهٔ اعتبار هویت.
  - ثبت و دریافت کلیدها و IPهای تخصیص‌یافته با پیاده‌سازی خود CoreDeck.
  - ذخیره امن Private Key و امکان حذف/بازیابی کنترل‌شده.
  - اعتبارسنجی DER با بررسی کامل P-256، شامل صحت نقطهٔ کلید عمومی روی منحنی؛ تست رگرسیون برای کلید خارج از منحنی اضافه شده است (هنوز اجرا نشده).
  - ارسال درخواست‌های WARP فقط از HTTPS مجاز است؛ HTTP فقط برای endpoint محلی loopback در تست‌ها پذیرفته می‌شود و Redirect همچنان غیرفعال است.
  - عدم نمایش Secret در Log، Clipboard، Export و پیام خطا.

- [~] P1-03 — Builder و Validation نسخه‌دار MASQUE H2/H3 پیاده‌سازی شده؛ تست Data Plane واقعی روی شبکه‌های هدف باقی است.
  - تعیین نوع CONNECT و پروفایل واقعی WARP مطابق نسخه Core.
  - پشتیبانی و تست جداگانه H2 و H3.
  - اعتبارسنجی IPv4/IPv6، SNI، Pin و کلیدها.
  - تست بومی با sing-box-lx دقیقاً همان نسخهٔ نصب‌شده.
  - نمایش دلیل عدم پشتیبانی در نسخه/Build Tag ناسازگار.

- [~] P1-04 — قابلیت‌های sing-box-lx و Builder/Editor پیاده‌سازی شده؛ ماتریس نسخه‌ای Xray و تست سرور واقعی باقی است.
  - ماتریس ترکیب‌های Xray و sing-box-lx بر اساس نسخه.
  - تست TCP/TLS، XHTTP modeها و REALITY با پارامترهای صحیح.
  - فیلدهای ناسازگار یا نامعتبر پیش از ذخیره رد شوند.
  - عدم تبدیل یا حذف خاموش فیلدهای ناشناخته.

- [~] P1-05 — AWG 2.0/3.x و کنترل اختلاط فیلدها پیاده‌سازی شده؛ Import فایل .conf و تست سرور واقعی باقی است.
  - تعیین دقیق AWG 1.x/2.0/3.x و Build Tag موردنیاز.
  - Parser/Importer برای فرمت‌های پشتیبانی‌شده.
  - اعتبارسنجی وابستگی پارامترها و جلوگیری از اختلاط نسل‌ها.
  - عدم Fallback به WireGuard عادی در صورت نبود پشتیبانی.
  - تست کانفیگ با باینری واقعی و نسخهٔ سازگار.

- [~] P1-06 — Auto Select فعال، Probe هم‌زمان محدود، آزمون مجدد پنج گزینه برتر، Throughput خودکار برای سه گزینهٔ برتر، امتیازدهی Reliability/Jitter و Last-known-good شبکه پیاده‌سازی شده؛ Probe مستقل DNS/TLS/UDP، packet-loss واقعی و Recovery پس از قطع هنوز باقی است.
  - Probe محدود و قابل لغو برای DNS، TCP، TLS، QUIC/UDP و Handshake واقعی.
  - تست Data Plane با HTTP از داخل تونل.
  - اندازه‌گیری مجزای Latency، Loss، Throughput و Stability.
  - امتیازدهی قابل توضیح و انتخاب مسیر سالم.
  - Last-known-good به تفکیک شبکه و تشخیص تغییر Network.
  - Fallback فقط میان حالت‌های واقعاً سازگار؛ بدون وعدهٔ دورزدن قطعی فیلترینگ.

- [~] P1-07 — Bridge Manager، Smart Connect، Bootstrap/Control و Chain در سورس وجود دارند؛ تأیید زنده روی شبکه هدف باقی است.
  - تست Tor عادی و هر Pluggable Transport نصب‌شده.
  - صحت Bridge Scanner، فیلتر، انتخاب چندتایی، نتیجه و Timestamp.
  - تأیید Bootstrap واقعی و Exit IP از مسیر SOCKS.
  - New Identity و Restart بدون باقی‌ماندن Process.
  - استفاده Tor به‌عنوان Hop در Chain و رفتار Dependency هنگام Stop/Crash.
  - Transportهای Tor فقط در چارچوب Core/مؤلفه‌های رسمی موردنیاز Tor مدیریت شوند؛ کلاینت VPN مستقل اضافه نشود.

- [~] P1-08 — HTTP Data Plane probe برای مسیر/Chain وجود دارد، گزارش مستقل TCP/Real/Speed هر Hop در کنار نتیجه کل Chain نمایش داده می‌شود و Dependency failure بدون Direct fallback مدیریت می‌شود؛ پذیرش زنده باقی است.
  - اثبات عبور داده از Outbound انتخاب‌شده، نه صرفاً اجرای Process یا TCP connect.
  - تست چند Hop با سرور قابل‌دسترسی و بررسی IP خروجی هر مرحلهٔ قابل مشاهده.
  - تست توقف و خرابی Hop میانی و عدم Direct fallback.
  - نتایج TCP، Tunnel و Speed در UI جدا باشند.

## P2 — حفاظت شبکه و مدیریت سیستم‌عامل

- [~] P2-01 — DNS Policy ساختاری و اعتبارسنجی‌شده پیاده‌سازی شده؛ پذیرش Native Core و Leak Diagnostics باقی است.
  - مدل مشترک DNS، ترجمه جداگانه Xray/sing-box، UI و اعتبارسنجی در Controller/Repository اضافه شده است.
  - UDP/TCP/TLS/HTTPS، Bootstrap resolver، Detour، Ruleهای دامنه/IP و جلوگیری از resolver cycle در مسیر sing-box.
  - سازگاری Xray و sing-box-specific errors صریح هستند؛ فیلدهای Xray ناشناخته بی‌صدا حذف نمی‌شوند.
  - داده از ستون JSON فعلی استفاده می‌کند و Migration جدید لازم نداشته است.
  - تست‌های واحد نوشته شده‌اند اما اجرا نشده‌اند؛ native checker و تست نشت DNS هنوز لازم‌اند.
  - مشخصات: [DNS_POLICY.md](networking/DNS_POLICY.md).

- [ ] P2-02 — IPv4/IPv6 و Leak Diagnostics.
  - تست خروج IPv4 و IPv6.
  - تست DNS از Interface فیزیکی و تونل.
  - بررسی Startup، Reconnect، قطع Core و Shutdown.
  - نمایش دقیق وضعیت واقعی، نه صرفاً Toggle UI.

- [ ] P2-03 — Kill Switch.
  - حالت Normal و Strict با تعریف Fail-open/Fail-closed.
  - اعمال Firewall/Route به‌صورت Transaction.
  - Rollback در شکست Start، Crash و خروج برنامه.
  - تست باقی‌نماندن Ruleهای یتیم.

- [ ] P2-04 — Global TUN برای Linux.
  - سرویس شبکهٔ مستقل CoreDeck با مدیریت Permission.
  - Interface، Policy Routing، DNS و nftables در یک تراکنش.
  - فقط یک مالک Global TUN در هر لحظه.
  - Proxy Mode سایر Instanceها و Chain Hopها مستقل بماند.
  - فقط پس از تأیید Interface، Route و Data Plane وضعیت Active نمایش داده شود.

- [ ] P2-05 — اصلاح Runtime selection و Core Manager.
  - تصمیم روشن درباره انتخاب Core در سطح Instance در برابر تنظیم پیش‌فرض برنامه.
  - ثبت نسخه، مسیر، معماری، Hash، Build Tag و منبع Core.
  - پشتیبانی از Rollback و نسخه‌های قبلی بررسی‌شده.
  - مدیریت مسیر دستی با Version Probe و پیام خطا.

## P3 — معماری، پایداری و کارایی

- [ ] P3-01 — شکستن ApplicationController به Controller/Serviceهای مستقل.
  - Instance، Profile، Server، Subscription، Chain، Core، Tor، Backup، Traffic و Settings.
  - حفظ API سازگار QML در طول مهاجرت و حذف تدریجی APIهای تکراری.
  - تست واحد برای هر سرویس.

- [ ] P3-02 — حذف منطق دامنه و شبکه از QML.
  - انتقال منطق ساخت Instance/Chain، Routing/DNS و تصمیم‌های اتصال به C++.
  - QML فقط Model را نمایش دهد و Command ارسال کند.
  - نگه‌داشتن State صرفاً نمایشی در App.qml.

- [ ] P3-03 — مدل‌های دادهٔ واکنشی.
  - جایگزینی آرایه‌های QVariant بازسازی‌شونده با QAbstractListModel مناسب.
  - جلوگیری از بازسازی کامل Dashboard با هر Tick ترافیک.
  - حذف N+1 query و بارگذاری دسته‌ای Profile/Server.
  - Profiling برای تعداد زیاد Instance/Profile/Server.

- [ ] P3-04 — Timer، Signal و Polling.
  - کاهش Polling غیرضروری.
  - ارسال Signal فقط برای دادهٔ تغییرکرده.
  - پیشرفت تست‌ها و عملیات شبکه Event-driven باشد.
  - جلوگیری از Freeze رابط کاربری در عملیات طولانی.

- [ ] P3-05 — پایداری Process و Port.
  - تخصیص پورت با روش اتمیک و مدیریت Race.
  - پاک‌سازی Processهای فرزند در Crash/Exit.
  - تست Restart، Auto-start و چند Instance هم‌زمان.
  - محدودیت مصرف منابع و Log rotation.

- [ ] P3-06 — System Tray و سازگاری Desktop.
  - Abstraction برای Tray با رفتار قابل اتکا در Linux/Wayland و Windows.
  - عدم وابستگی اجباری به Qt.labs.platform.
  - تست Minimize/Restore/Exit و رفتار هنگام بستن پنجره.

## P4 — رابط کاربری، ترجمه و تحویل

- [ ] P4-01 — ممیزی بصری همهٔ صفحات در Light/Dark و RTL.
  - Dashboard، Instance Manager، Profile Manager، Core Manager، Tor، Chain، Config Editor، Settings، Logs و Statistics.
  - بررسی فاصله‌ها، اندازه دکمه‌ها، رنگ‌ها، Focus/Hover، Context Menu و Popup.
  - Resize، پنجره کوچک، مانیتور عریض و High-DPI.

- [ ] P4-02 — تکمیل ترجمه‌ها.
  - استخراج رشته‌های ثابت QML/C++.
  - تکمیل فارسی، روسی و چینی.
  - حذف رشته‌های ترکیبی/ترجمه‌نشده و تست RTL واقعی.

- [ ] P4-03 — تکمیل Settings.
  - فهرست تمام گزینه‌ها، مقدار پیش‌فرض، محل ذخیره و مصرف‌کننده.
  - General، Appearance، Cores، Network، Storage، Updates و Advanced.
  - Reset، Migration و اعتبارسنجی مقدارها.

- [ ] P4-04 — تکمیل Config Editor.
  - انتخاب کانفیگ بر اساس Instance و جلوگیری از ویرایش کانفیگ Instance دیگر.
  - هشدار Unsaved Changes هنگام تعویض/خروج.
  - Diff، Reset و Restore نسخهٔ قبلی.
  - Validation با Core متناظر و حفظ Unknown Fields.

- [ ] P4-05 — Backup/Restore و Portable.
  - تست Backup شامل DB، Config، Settings، Log و Secretهای مجاز.
  - Restore با Migration و Safety Copy.
  - اجرای Portable پس از انتقال پوشه.
  - عدم قرارگرفتن Core Binary یا Artifact در Git.

- [ ] P4-06 — مستندات و سیاست انتشار.
  - همگام‌سازی STATUS، REPORT، ROADMAP و TASKS با Commit واقعی.
  - نگهداری راهنماهای چهارزبانه مطابق معماری CoreDeck-native.
  - ثبت ماتریس نسخه/معماری/قابلیت.
  - Build و تست نهایی فقط طبق دستور Maintainer و با سقف منابع تعریف‌شده.

## 4. ترتیب اجرای واقعی

1. P0-01 تا P0-06: بستن رفتارهای ناامن و تثبیت Instance/Chain.
2. P1-01 تا P1-05: قابل‌اعتماد کردن Coreها و پروتکل‌های جدید.
3. P1-06 تا P1-08: اتصال هوشمند، Tor و اثبات Data Plane.
4. P2-01 تا P2-05: DNS، Leak Protection، Kill Switch و TUN.
5. P3-01 تا P3-06: Refactor و کارایی؛ برخی زیرکارها می‌توانند پیش از P2 به‌صورت تدریجی انجام شوند، اما API عمومی را بدون تست نشکنند.
6. P4-01 تا P4-06: QA بصری، ترجمه، Settings و تحویل نهایی.

## 5. معیار بستن هر تسک

هر تسک فقط وقتی Done می‌شود که:
- پیاده‌سازی Backend و UI مرتبط کامل باشد؛
- داده و تنظیمات پایدار ذخیره و بازیابی شوند؛
- خطاها و حالت‌های شکست پوشش داده شوند؛
- تست مرتبط نوشته شده باشد؛
- تست/Build فقط در صورت اجازهٔ Maintainer اجرا شود و نتیجهٔ واقعی ثبت شود؛
- اگر UI دارد، اجرای واقعی و تأیید بصری جداگانه ثبت شود؛
- Commit روی `master` باشد و هیچ Artifact یا Core Binary به Git اضافه نشده باشد.

## 6. محدودیت‌های اجرای کار

- Branch جدید ایجاد نشود؛ تمام تغییرات روی `master`.
- تست‌ها را می‌توان نوشت، اما بدون درخواست صریح اجرا نشوند.
- CI اجرا یا فعال نشود.
- Build پیشنهادی باید تک‌پردازشی و با سقف سخت حافظهٔ ۴ GiB باشد.
- هیچ قابلیت ناقص یا صرفاً نمایشی Done اعلام نشود.
- هیچ کلاینت مستقل VPN/Proxy به‌عنوان Runtime جایگزین CoreDeck اضافه نشود.
