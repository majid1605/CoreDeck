# CoreDeck — Master Task Tracker

> **مرجع اولویت اجرا:** [ممیزی وضعیت و فهرست اولویت‌دار پروژه](../PROJECT_AUDIT_AND_PRIORITY.md). این فایل چک‌لیست تفصیلی تاریخی/عملیاتی است؛ اگر وضعیت یا اولویت آن با ممیزی جدید تعارض داشت، ابتدا سورس فعلی بررسی و سند ممیزی مبنا قرار گیرد.

> **این فایل مرجع اصلی پیگیری کارهای CoreDeck است.** از این پس هر قابلیت، اصلاح، باگ یا تصمیم اجرایی جدید باید در همین فایل ثبت شود. وضعیت تسک‌ها فقط پس از پیاده‌سازی و بررسی شواهد واقعی تغییر می‌کند؛ صرف نوشتن کد یا بررسی ظاهری کد به معنی انجام‌شدن نیست.

- Repository: `majid1605/CoreDeck`
- Branch: `master`
- Project stack: C++20, Qt 6 Quick/QML only (no Qt Widgets), CMake, SQLite
- اولویت Core: Xray؛ معماری قابل توسعه برای sing-box و Coreهای آینده
- وضعیت‌ها:
  - [ ] انجام‌نشده
  - [x] انجام‌شده و دارای شواهد/تأیید
  - [~] در حال انجام یا نیازمند تکمیل/بازبینی
  - [!] مسدود یا نیازمند تصمیم
- هر تسک باید شناسه یکتا داشته باشد. تسک جدید با شناسه جدید به انتهای بخش مرتبط اضافه شود؛ شناسه تسک حذف‌شده دوباره استفاده نشود.
- هنگام اتمام هر تسک، وضعیت، تاریخ، خلاصه تغییرات و روش/نتیجه تست در بخش آن ثبت شود.
- **هیچ تسکی صرفاً با ادعای عامل یا بررسی کد تیک نمی‌خورد؛ تست مرتبط باید اجرا شود.** برای موارد UI، بررسی در اجرای واقعی برنامه و هر دو تم روشن/تیره لازم است.

---

## 0. وضعیت موجود و قابلیت‌های تأییدشده

موارد زیر بر اساس مستندات فعلی پروژه در `docs/ROADMAP.md` و `docs/ARCHITECTURE.md` ثبت شده‌اند. در صورت مشاهده مغایرت در کد یا تست‌ها، وضعیت باید اصلاح شود.

### پایه و مدیریت Instance
- [x] BASE-001 — ساختار C++20 / Qt6 / CMake.
- [x] BASE-002 — مدل دامنه و رجیستری Instance.
- [x] INS-001 — ذخیره‌سازی SQLite و محدودیت یکتایی/تداخل پورت‌ها.
- [x] INS-002 — بارگذاری Instanceها و ایجاد Default Instance.
- [x] INS-003 — ذخیره آخرین Instance فعال.
- [x] INS-004 — ذخیره و بازیابی Auto-start.
- [x] INS-005 — تخصیص پورت‌های آزاد و جلوگیری از تداخل.
- [x] INS-006 — ذخیره Profile و Server انتخاب‌شده برای هر Instance.
- [x] INS-007 — ویرایش، حذف، تکثیر و منوی زمینه Instance.
- [x] INS-008 — Start/Stop و Start All/Stop All.
- [x] INS-009 — مدیریت مستقل فرایند Core و گزارش خطا.
- [x] INS-010 — نمایش و نگهداری Log اختصاصی Instance.
- [x] INS-011 — حذف Instance فقط پس از Stop/Failed و تأیید کاربر؛ ProcessManager entry و فایل‌های Config/Log/Instance پاک می‌شوند؛ تست Process removal و CI Linux/Windows موفق، run `46906898033` (2026-12-02).
- [x] INS-012 — رزرو پورت مشتق‌شده API (`socks + 20000`) برای همه Coreها و جلوگیری از تداخل آن با HTTP همان Instance در Repository و SQLite Trigger؛ تست‌های DB جدید/Legacy و برخورد پورت بین Instanceها در Linux و Windows موفق شدند (2026-12-02).

### Coreها و ساخت کانفیگ
- [x] CORE-001 — قرارداد Core Adapter و کشف فایل اجرایی Xray.
- [x] CORE-002 — ساخت کانفیگ مستقل Xray برای هر Instance.
- [x] CORE-003 — نظارت مستقل بر Processها با QProcess.
- [x] CORE-004 — انتخاب مسیر اجرایی Xray و sing-box، اعتبارسنجی نسخه و ذخیره مسیر سفارشی.
- [x] CORE-005 — نصب نسخه پایدار رسمی Xray و sing-box با بررسی SHA-256 و جایگزینی امن.
- [x] CORE-006 — نصب داده‌های geoip/geosite و حفظ مسیرهای نسبی در نسخه Portable.
- [x] CORE-007 — ساخت کانفیگ sing-box برای پروتکل‌های پشتیبانی‌شده طبق Roadmap.
- [x] CORE-008 — اعتبارسنجی کانفیگ تولیدشده با باینری Core انتخاب‌شده.
- [x] CORE-009 — ویرایش Raw JSON برای Xray با اعتبارسنجی و حفظ فیلدهای ناشناخته.
- [ ] CORE-010 — پشتیبانی کامل و قابل آزمون از External Core Adapterها.
- [x] CORE-011 — بررسی و تکمیل پشتیبانی Chain در Coreهای مختلف؛ Xray و sing-box هر دو Chain چندمرحله‌ای را تولید و با باینری واقعی اعتبارسنجی می‌کنند. شواهد: CI run `46850183540`، هر دو سیستم‌عامل موفق (2026-12-02).
- [x] CORE-012 — اعتبارسنجی کانفیگ Xray و sing-box با Process غیرهم‌زمان پیش از Launch، Timeout پانزده‌ثانیه‌ای و لغو با Stop/Restart؛ تست انتخاب آرگومان و CI Linux/Windows موفق، run `46906898033` (2026-12-02).

### Profile، Server و Subscription
- [x] PRF-001 — ذخیره‌سازی مستقل Profile و Server.
- [x] PRF-002 — تب‌های Profile و مدیریت پایه Server.
- [x] PRF-003 — تجزیه Share Linkهای VLESS، VMess، Trojan و Shadowsocks.
- [x] PRF-004 — ذخیره Subscription و به‌روزرسانی HTTP.
- [x] PRF-005 — جایگزینی تراکنشی سرورهای Subscription.
- [x] PRF-006 — به‌روزرسانی دوره‌ای Subscription.
- [x] PRF-007 — تست سازگاری Parser برای URIهای پشتیبانی‌شده.
- [x] PRF-008 — ویرایش، فعال/غیرفعال‌سازی، مرتب‌سازی و منوی زمینه Server.
- [x] PRF-009 — تکثیر Profile به‌صورت تراکنشی؛ ID مستقل برای Profile/Subscription/Server، remap شناسه‌های Chain، حفظ تنظیمات و Rollback کامل در صورت Chain خراب؛ تست Repository در Linux و Windows موفق (2026-12-02).
- [x] PRF-010 — Chain Builder تصویری Xray با ترتیب Hopها و ذخیره تنظیمات برای Instance.
- [x] PRF-011 — حذف Subscription دارای Server یا Chain وابسته در UI و Repository مسدود می‌شود؛ تست حفاظت داده و rollback در Linux و Windows موفق شد (2026-12-02).

### عملیات، تست و تحویل
- [x] OPS-001 — تست TCP reachability و latency با برچسب‌گذاری صحیح TCP.
- [x] OPS-002 — Traffic Counter مستقل برای Xray از StatsService و sing-box از Clash API محلی `/traffic`؛ جریان زنده، شمارنده تجمعی، نرخ لحظه‌ای و به‌روزرسانی in-place رابط پیاده‌سازی شد؛ انتقال واقعی ۵۱۲ KiB از HTTP Proxy و افزایش non-zero شمارنده‌های Upload/Download در Linux و Windows تأیید شد (2026-12-02).
- [x] OPS-003 — بررسی تونل HTTP و اندازه‌گیری قابل تنظیم دانلود/آپلود از SOCKS5.
- [x] OPS-004 — بررسی SOCKS5 برای سرورهای فعال Profile با Core متناظر، پیشرفت و لغو.
- [x] OPS-005 — خروجی Backup سازگار SQLite با VACUUM INTO.
- [x] OPS-006 — Restore اعتبارسنجی‌شده با نسخه پشتیبان پیش از جایگزینی.
- [x] OPS-007 — بازیابی محدود پس از Crash با حداکثر سه Restart و تأخیر افزایشی.
- [x] OPS-008 — Log چرخشی محدود برای هر Instance.
- [x] OPS-009 — بسته‌بندی Portable لینوکس و ویندوز و تست اجرای جابه‌جاشده طبق Roadmap.
- [x] OPS-010 — تست ماندگاری داده‌های Instance/Profile/Server/Subscription پس از Restart.
- [x] OPS-011 — Backup کامل DB، JSONها، Logها و تنظیمات برنامه با Manifest.
- [x] OPS-012 — Migration نسخه‌بندی‌شده و تراکنشی Schema.
- [ ] OPS-013 — تست End-to-End طولانی‌مدت، Crash/Restart soak test و Performance profiling.
- [ ] OPS-014 — تأیید نهایی Artifactهای انتشار با اجرای واقعی روی سیستم‌های هدف.
- [~] OPS-015 — Test All Tunnels مسیرهای Proxy Chain را با ترتیب Hopها resolve و با Core متناظر اعتبارسنجی می‌کند؛ تست Resolver و اعتبارسنجی کانفیگ‌های Chain با Core واقعی موفق‌اند؛ تست egress انتهابه‌انتها با سرور قابل‌دسترسی هنوز باقی است (2026-12-02).
- [x] OPS-016 — آمار Upload/Download برای sing-box با Clash API محدود به loopback، پورت API رزروشده هر Instance و Bearer secret تصادفی per-run؛ توکن نامعتبر با 401 رد شد و انتقال واقعی ۵۱۲ KiB از Proxy باعث افزایش شمارنده‌های API شد؛ Linux و Windows موفق (2026-12-02).
- [~] OPS-017 — به‌روزرسانی لحظه‌ای Traffic در کارت‌ها، جدول‌ها و نمودار بدون بازسازی کل Dashboard؛ کد Build شده و تست UI/پروفایل هنوز باقی است (2026-12-02).
- [~] NAV-013 — پس از ساخت یا Duplicate شدن Profile، Sidebar و Overview بدون Restart به‌روز می‌شوند؛ کد پیاده‌سازی شده، تست تعاملی UI هنوز باقی است (2026-12-02).

---

## 1. مدل دامنه و رابطه Profile / Instance / Server

### هدف
مدل برنامه باید روشن کند که Profile فضای نگهداری سرورها و Subscriptionهاست و Instance واحد اجرای Core و عبور ترافیک است. یک Instance می‌تواند هر نوع Server قابل پشتیبانی را انتخاب کند؛ نوع پروتکل نباید باعث محدودشدن مفهوم Assignment شود.

- [x] MODEL-001 — بازبینی مدل‌های فعلی Profile، Instance، Server و Chain پیش از تغییر UI؛ بازبینی کد Repository، Schema و تست‌ها انجام شد (2026-12-02).
- [x] MODEL-002 — رابطه Profile و Instance با partial unique index در SQLite enforce شده؛ migration نسخه 4 تکرارهای قدیمی را بدون حذف Instanceها رفع می‌کند و تست دارد (2026-12-02).
- [x] MODEL-003 — Chain به‌صورت Server Entry متعلق به Profile ذخیره می‌شود؛ تعریف Hopها در `settings_json` قرار دارد و تست Builder/Repository موجود است (2026-12-02).
- [x] MODEL-004 — Server و Chain با UUID پایدار شناخته می‌شوند و ارجاع Hopها/Instanceها بر اساس ID است؛ تست‌های Repository و Builder موجود است (2026-12-02).
- [x] MODEL-005 — Assignment در مدل Instance بر اساس Server ID و Profile ID است و به نام یا شماره ردیف وابسته نیست؛ تست مالکیت و Assignment در Repository پاس می‌شود (2026-12-02).
- [x] MODEL-006 — مسیر Builder/Adapter برای Xray و sing-box و اعتبارسنجی کانفیگ Chain با باینری متناظر در CI بررسی می‌شود؛ run `46850183540` موفق (2026-12-02).
- [x] MODEL-007 — Migration تراکنشی و Rollback در خطا؛ migration یک‌به‌یک Profile/Instance داده‌های Instanceهای تکراری را حفظ و Assignmentهای اضافه را detach می‌کند؛ تست دارد (2026-12-02).
- [x] MODEL-008 — تست‌های Repository برای مالکیت Profile/Server، رابطه یک‌به‌یک و migration قدیمی موجود و CI لینوکس/ویندوز موفق (run `46850183540`, 2026-12-02).

## 2. Dashboard — یک کارت برای هر Instance

> وضعیت 2026-12-02 روی master: کارت‌ها Instance-centric هستند؛ دکمه‌های Start/Stop/Restart روی هر کارت به Runtime متصل شدند، Context Menu وضعیت جاری را دوباره از Registry می‌خواند، Empty State دکمه ساخت Instance دارد و محاسبات موقعیت Grid تست‌پذیر شدند. CI Linux/Windows و Portable در حال اجراست؛ تا نتیجه موفق، موارد زیر [~] باقی می‌مانند. تأیید بصری نهایی روی سیستم واقعی و هر دو Theme همچنان لازم است.

- [~] DASH-001 — بازبینی و حذف ساختارهای اشتباه یا باقی‌مانده Dashboard که به‌جای Instance، کارت Profile یا Server نشان می‌دهند؛ کارت‌های Dashboard فقط از registry_.all() ساخته می‌شوند.
- [~] DASH-002 — نمایش دقیقاً یک کارت برای هر Instance ذخیره‌شده.
- [~] DASH-003 — نمایش نام Instance، Profile مرتبط، Server/Chain انتخاب‌شده، Core، وضعیت اجرا و اطلاعات عملیاتی قابل اتکا.
- [~] DASH-004 — نمایش SOCKS/HTTP Port، Traffic و سایر جزئیات Instance فقط در کارت/جزئیات Instance، نه کارت Profile.
- [~] DASH-005 — دکمه‌ها و عملیات Start، Stop، Restart و وضعیت خطا برای هر کارت، با اتصال به Runtime واقعی.
- [~] DASH-006 — پشتیبانی از Start All و Stop All بدون قفل‌کردن رابط کاربری.
- [~] DASH-007 — کلیک روی کارت، بازکردن/انتخاب صفحه مدیریت همان Instance با استفاده از UUID.
- [~] DASH-008 — منوی راست‌کلیک کارت Instance شامل عملیات متناسب: Start، Stop، Restart، Edit، Duplicate، Open Logs و Delete؛ وضعیت Runtime هنگام بازشدن منو از Registry خوانده می‌شود و عملیات نامعتبر غیرفعال‌اند.
- [~] DASH-009 — به‌روزرسانی کارت‌ها هنگام تغییر تنظیمات، Profile/Server انتخابی، وضعیت Process و Traffic؛ مقادیر Traffic بدون بازسازی کارت به‌روزرسانی می‌شوند.
- [~] DASH-010 — طراحی Empty State برای نبود Instance همراه با CTA واقعی ساخت Instance.
- [~] DASH-011 — تست رفتار Dashboard با تعداد کم و زیاد Instance و تغییر وضعیت‌های Runtime؛ تست‌های Grid و state-action افزوده/موجودند.
- [~] DASH-012 — یکسان‌سازی ابعاد کارت‌ها و چیدمان Responsive: ارتفاع ثابت ۱۸۴px، عرض یکسان در هر ردیف با بازه ۲۷۰ تا ۳۴۰px، محاسبه ستون‌ها با عرض واقعی، Reflow هنگام Resize و سطح رنگ ظریف مبتنی بر Theme. تست واحد محاسبات اضافه؛ بازبینی بصری در اجرای واقعی هنوز لازم است (2026-12-02).

## 3. صفحه Profile — سرورها، Subscriptionها و Instance مرتبط

> بازبینی 2026-12-03: کد موجود برای Profile workspaces، Sidebar/زیرمنوهای پویا، Server/Subscription context menus، Chain Server entries، Pin/Drag & Drop و انتخاب Server/Chain برای Instance تأیید شد. Empty Stateهای Profile و تست جداسازی داده‌ها اضافه شدند. این گروه‌ها [~] هستند، نه [x]؛ تست تعاملی UI/Visual QA هنوز اجرا نشده و Export مستقل Profile/Chain و egress واقعی نیز در تسک‌های مربوط باقی است.

- [~] PRFUI-001 — هر Profile صفحه/تب اختصاصی داشته باشد و شناسه Profile در تمام مسیرهای Navigation، Refresh و عملیات استفاده شود.
- [~] PRFUI-002 — صفحه Profile فقط Serverها و Subscriptionهای متعلق به همان Profile را نشان دهد.
- [~] PRFUI-003 — نمایش کارت یا بخش Instance اختصاص‌یافته به همان Profile؛ هیچ Instance نامرتبطی در صفحه نشان داده نشود.
- [~] PRFUI-004 — نمایش فهرست Serverهای Profile، شامل Serverهای معمولی و Chainها در یک فهرست واحد.
- [~] PRFUI-005 — نمایش وضعیت فعال/غیرفعال، پروتکل، نام، آدرس و اطلاعات مرتبط Server بدون مخلوط‌شدن داده‌های Profileهای دیگر.
- [~] PRFUI-006 — نمایش و مدیریت Subscriptionهای همان Profile.
- [~] PRFUI-007 — عملیات افزودن، ویرایش، حذف، فعال/غیرفعال‌سازی، Import/Export و Refresh متناسب با مدل موجود.
- [~] PRFUI-008 — منوی راست‌کلیک کارت/عنوان Profile شامل Rename، Edit، Duplicate، Refresh Subscriptions، Add Server و Delete طبق امکان و مجوز.
- [~] PRFUI-009 — منوی راست‌کلیک Server شامل Edit، Enable/Disable، Pin/Unpin، Copy، Duplicate، Test، Assign to Instance و Delete.
- [~] PRFUI-010 — منوی راست‌کلیک Subscription شامل Edit، Refresh، Enable/Disable و Delete.
- [~] PRFUI-011 — Empty State مستقل برای Profile بدون Server، بدون Subscription یا بدون Instance مرتبط.
- [~] PRFUI-012 — تست جداسازی داده‌ها و عملیات بین چند Profile.

## 4. Sidebar و Navigation کشویی

> بازبینی 2026-12-03: زیرمنوهای پویا، Expand/Collapse پایدار، انتخاب بر اساس UUID، Context Menu و Refresh بدون Restart در کد موجودند؛ انتخاب Instance از Sidebar اکنون فیلتر جست‌وجو را پاک می‌کند. تست UI در DPI/پنجره‌های مختلف و بررسی واقعی Themeها همچنان لازم است.

> وضعیت شاخه `feat/sidebar-profile-navigation-chain-entry` (2026-12-02): کد حذف Servers مستقل، بازشدن/بسته‌شدن پایدار زیرمنوها، انتخاب بر اساس UUID و عرض منعطف Sidebar ثبت شده است. هیچ مورد NAV تا عبور CI و تست تعاملی در اندازه‌های مختلف پنجره و هر دو Theme به‌عنوان انجام‌شده علامت نمی‌خورد.

- [~] NAV-001 — بازطراحی Sidebar با گروه‌های اصلی و زیرمنوهای Expand/Collapse.
- [~] NAV-002 — بخش Profiles دارای زیرمنوی پویا شامل فهرست تمام Profileها باشد.
- [~] NAV-003 — انتخاب Profile از زیرمنو، تب/صفحه همان Profile را بر اساس UUID باز کند یا به آن برود.
- [~] NAV-004 — بخش Instances دارای زیرمنوی پویا شامل فهرست تمام Instanceها باشد.
- [~] NAV-005 — انتخاب Instance از زیرمنو، جزئیات همان Instance را باز کند.
- [~] NAV-006 — وضعیت باز/بسته بودن گروه‌ها و آیتم انتخاب‌شده واضح و پایدار باشد؛ در صورت مناسب‌بودن در تنظیمات ذخیره شود.
- [~] NAV-007 — اضافه/حذف/تغییرنام Profile یا Instance باید زیرمنوها را بدون Restart به‌روز کند.
- [~] NAV-008 — منوی راست‌کلیک برای آیتم‌های اصلی Sidebar و زیرمنوها با Actionهای مخصوص همان نوع آیتم.
- [~] NAV-009 — منوی راست‌کلیک Profile در Sidebar شامل Rename/Edit، Duplicate، Add Server، Refresh و Delete طبق شرایط.
- [~] NAV-010 — منوی راست‌کلیک Instance در Sidebar شامل Start/Stop/Restart، Edit، Duplicate، Logs و Delete طبق شرایط.
- [~] NAV-011 — Navigation با پنجره کوچک، DPI متفاوت و تعداد زیاد Profile/Instance بدون Clip یا اسکرول افقی کار کند.
- [~] NAV-012 — تست Navigation با UUIDهای واقعی و جلوگیری از اتکا به نام یا index تب.

## 5. Context Menu یکپارچه و عملیات راست‌کلیک
> تکمیل 2026-12-03: Context Menuهای Instance/Profile/Server/Subscription با Factoryهای مشترک ساخته شدند؛ وضعیت Runtime، حالت‌های خالی، in-flight بودن Subscription، نوع Chain، مرز جابه‌جایی ردیف و قابلیت‌های واقعی هر Profile در فعال/غیرفعال‌سازی Actionها اعمال می‌شود. تست‌های Factory برای حالت‌های Stopped/Starting/Running/Stopping/Failed و Profile/Server/Subscription اضافه شدند. تأیید بصری/تعامل نهایی در اجرای دستی همچنان Gate جداگانه است.


- [x] CTX-001 — ایجاد الگوی مشترک برای ساخت Context Menu بر اساس نوع Entity و وضعیت آن.
- [x] CTX-002 — کارت‌های Dashboard، کارت/عنوان Profile، ردیف Server، ردیف Subscription و آیتم‌های Sidebar منوی زمینه مناسب داشته باشند.
- [x] CTX-003 — برای منوهای اصلی و زیرمنوهای Sidebar، فقط Actionهای مرتبط با نوع آیتم نمایش داده شود.
- [x] CTX-004 — وضعیت Runtime در لحظه منو بررسی شود؛ مثلاً Start برای Instance در حال اجرا غیرفعال و Stop برای Instance متوقف غیرفعال باشد.
- [x] CTX-005 — عملیات مخرب مانند Delete تأیید بگیرند و حذف آبشاری/وابستگی‌ها شفاف باشد.
- [x] CTX-006 — Shortcutها و Actionهای مشترک از یک منبع تعریف شوند تا Toolbar، منو و راست‌کلیک رفتار متناقض نداشته باشند.
- [x] CTX-007 — تست Actionها، وضعیت‌های فعال/غیرفعال و جلوگیری از اجرای دوباره عملیات هم‌زمان.

## 6. افزودن Server و ساخت Proxy Chain

> وضعیت 2026-12-03: مسیر ساخت/ویرایش Chain در `Add → Server → Proxy Chain` قرار دارد و Chain به‌عنوان Server Entry در Profile ذخیره می‌شود. CHAIN-010 و CHAIN-011 تکمیل شده‌اند: آرشیو نسخه‌دار مستقل Chain همراه Hopها، remap شناسه‌ها هنگام Import به Profile دیگر، reuse وابستگی‌های همسان، و حذف اتمیک و محافظت‌شده از Chain/Hop/Subscription. اعتبارسنجی باینری واقعی Xray و sing-box و CI Linux/Windows موفق است؛ تست بصری دستی همچنان Gate جداگانه است.

### اصل طراحی
Chain خودش یک Server Entry محسوب می‌شود که از چند Server/Hop تشکیل شده است. کاربر باید آن را از مسیر **Add Server** بسازد و بعد مثل سایر Serverها در فهرست همان Profile ببیند، Pin کند و به Instance تخصیص دهد. منوی مستقل Chain در Sidebar یا منوی اصلی لازم نیست.

- [~] CHAIN-001 — انتقال مسیر دسترسی Chain Builder به منوی/فرم Add Server.
- [~] CHAIN-002 — حذف منوی مستقل Chain از Navigation و منوهای اصلی، بدون حذف قابلیت ساخت/ویرایش Chain.
- [~] CHAIN-003 — ساخت Chain به‌صورت Server Entry متعلق به Profile انتخاب‌شده.
- [~] CHAIN-004 — انتخاب چند Hop از Serverهای همان Profile با ترتیب قابل تغییر.
- [~] CHAIN-005 — امکان جابه‌جایی Hopها با Drag & Drop و کنترل ترتیب نهایی.
- [~] CHAIN-006 — امکان نام‌گذاری Chain و نمایش نوع آن در ستون/Badge پروتکل یا نوع Server.
- [~] CHAIN-007 — ذخیره‌سازی پایدار Chain و اعضای آن با ID، ترتیب و ارجاع معتبر؛ جلوگیری از وابستگی به نام یا شماره ردیف.
- [~] CHAIN-008 — ویرایش Chain موجود از همان فهرست Serverها و منوی راست‌کلیک آن.
- [~] CHAIN-009 — اعتبارسنجی Chain خالی، Hop تکراری، ارجاع حذف‌شده، ترتیب نامعتبر و چرخه/ساختار غیرمجاز.
- [x] CHAIN-010 — تعیین رفتار هنگام حذف یا غیرفعال‌کردن Hop مورد استفاده در Chain؛ هشدار و جلوگیری از خرابی خاموش.
- [x] CHAIN-011 — Import/Export و Backup/Restore برای Chainها.
- [~] CHAIN-012 — اتصال Chain انتخابی به Instance از همان مکانیزم عمومی Server Assignment.
- [~] CHAIN-013 — تولید کانفیگ صحیح برای Coreهای پشتیبانی‌کننده و پیام دقیق برای Coreهای فاقد پشتیبانی.
- [x] CHAIN-014 — تست‌های واحد/Repository/Migration و اعتبارسنجی کانفیگ Chain با باینری‌های واقعی Xray و sing-box در Linux و Windows CI؛ run `46850183540` موفق (2026-12-02).
> تکمیل 2026-12-03: فرمت نسخه‌دار `coredeck.proxy-chain` برای Export/Import اضافه شد؛ آرشیو شامل تعریف Chain و تمام Hopهاست. هنگام Import، Hopهای همسان در Profile مقصد با مقایسه معنایی JSON بازیابی/استفاده می‌شوند و Hopهای مفقود با IDهای جدید ایجاد و ارجاع‌های مرتب Chain بازنگاشت می‌شوند. نام‌های تکراری به‌صورت امن حل می‌شوند. حذف گروهی Server/Chain تراکنشی و اتمیک شد؛ حذف Hop بدون حذف/ویرایش Chain وابسته، حذف Chain متصل به Instance، Disable Hop وابسته و Subscription refresh/delete ناسازگار مسدود می‌شوند.


## 7. Pin کردن و مرتب‌سازی Serverها

- [~] PIN-001 — افزودن فیلد پایدار `is_pinned` و `pinned_order` برای Server Entry در محدوده هر Profile.
- [~] PIN-002 — امکان Pin کردن هر تعداد Server از منوی راست‌کلیک.
- [~] PIN-003 — امکان Unpin از منوی راست‌کلیک.
- [~] PIN-004 — نمایش Serverهای Pin‌شده در بخش/گروه مشخص و مرتب در ابتدای فهرست؛ Serverهای عادی همچنان قابل دسترسی باشند.
- [~] PIN-005 — Drag & Drop برای تغییر ترتیب Serverهای Pin‌شده.
- [~] PIN-006 — ذخیره فوری و پایدار ترتیب جدید و بازیابی آن پس از Restart.
- [~] PIN-007 — محدودکردن جابه‌جایی به محدوده Profile جاری؛ هیچ تغییری در Profile دیگر ایجاد نشود.
- [~] PIN-008 — تعریف رفتار Pin هنگام حذف، Duplicate یا Import سرور و Subscription refresh.
- [~] PIN-009 — تست تعداد زیاد Pin، جابه‌جایی، Unpin، Refresh و ماندگاری ترتیب.

## 8. تخصیص Server به Instance و مسیر عبور ترافیک

- [~] ASN-001 — انتخاب Server برای Instance از تمام Server Entryهای همان Profile، شامل پروتکل‌های منفرد و Chain.
- [~] ASN-002 — عدم محدودسازی Assignment به Trojan یا هر پروتکل خاص؛ نوع Server باید از مدل و Adapter تعیین شود.
- [~] ASN-003 — نمایش Server/Chain انتخاب‌شده در کارت Dashboard و صفحه Instance.
- [~] ASN-004 — ذخیره انتخاب بر اساس Server ID و Profile ID و اعتبارسنجی مالکیت Server.
- [~] ASN-005 — هنگام تغییر Profile یک Instance، Server انتخاب‌شده باید از Profile قبلی پاک/بازاعتبارسنجی شود؛ انتخاب ناسازگار نباید باقی بماند.
- [~] ASN-006 — تولید Outbound و مسیر ترافیک از Server یا Chain انتخاب‌شده برای Core فعال.
- [~] ASN-007 — نمایش خطای واضح برای Server حذف‌شده، غیرفعال، ناسازگار یا غیرقابل اجرا.
- [~] ASN-008 — تست اتصال Instance با Trojan، Shadowsocks، سایر پروتکل‌های پشتیبانی‌شده و Chain.
- [ ] ASN-009 — تست اطمینان از اینکه ترافیک Instance واقعاً از Outbound انتخاب‌شده عبور می‌کند، نه صرفاً اینکه Process اجرا شده باشد.

## 9. Settings کامل و ساختار زیرمنوها

- [ ] SET-001 — بازبینی تمام تنظیمات فعلی و تهیه فهرست گزینه‌ها، محل ذخیره و مصرف‌کننده هر گزینه.
- [~] SET-002 — ایجاد صفحه Settings با Navigation داخلی و زیرمنوهای روشن و قابل توسعه.
- [~] SET-003 — بخش Appearance: تم روشن، تیره و حالت سیستم؛ رنگ‌ها و اجزای UI باید از Palette/Theme فعال پیروی کنند.
- [~] SET-004 — بخش Appearance: تنظیم اندازه/تراکم رابط، فونت و مقیاس UI در محدوده پشتیبانی Qt.
- [~] SET-005 — بخش Appearance: پیش‌نمایش و اعمال تغییر تم بدون نیاز به Restart در صورت امکان.
- [~] SET-006 — بخش Cores: انتخاب Core پیش‌فرض، مسیر اجرایی، نسخه، اعتبارسنجی، نصب/به‌روزرسانی و مدیریت داده‌های Core.
- [ ] SET-007 — بخش Cores: تنظیمات اختصاصی هر Core با تفکیک گزینه‌های مشترک و گزینه‌های مخصوص Xray/sing-box.
- [ ] SET-008 — بخش General: شروع برنامه، رفتار هنگام بستن، Minimize to Tray، تأیید عملیات و زبان/منطقه در صورت پشتیبانی.
- [~] SET-009 — بخش Network/Proxy: تنظیمات مربوط به Inboundها، پورت‌ها، DNS و گزینه‌های عمومی شبکه، بدون تداخل با تنظیمات اختصاصی Instance.
- [ ] SET-010 — بخش Updates: سیاست بررسی و دریافت نسخه جدید برنامه/Coreها و نمایش منبع/نسخه.
- [~] SET-011 — بخش Storage/Backup: مسیر داده‌ها، Portable mode، محل Logها، Backup/Restore و پاک‌سازی کنترل‌شده.
- [ ] SET-012 — بخش Advanced: تنظیمات پیشرفته با توضیح، مقدار پیش‌فرض و هشدار برای گزینه‌های حساس.
- [ ] SET-013 — ذخیره تنظیمات با ساختار پایدار و Migration نسخه‌بندی‌شده؛ تنظیمات نامعتبر نباید باعث Crash شوند.
- [ ] SET-014 — تست بارگذاری، ذخیره، Reset و Migration تنظیمات.

## 10. JSON و ویرایشگرهای پیشرفته

- [ ] JSON-001 — تعیین فهرست دقیق JSONهای قابل مشاهده/ویرایش: تنظیمات برنامه، تنظیمات Core، Overrideهای Instance و کانفیگ تولیدشده.
- [~] JSON-002 — ایجاد UI مناسب برای مشاهده/ویرایش JSON با Syntax Highlighting، شماره خط و پیام خطا در صورت پشتیبانی فنی.
- [~] JSON-003 — اعتبارسنجی Syntax و Schema/قواعد Core پیش از Apply.
- [~] JSON-004 — تفکیک JSON خام تولیدشده از Override کاربر؛ تغییرات تولیدشده نباید Override را ناخواسته پاک کنند.
- [~] JSON-005 — حفظ کامل فیلدهای ناشناخته و گزینه‌های آینده هنگام Load/Edit/Save.
- [~] JSON-006 — نمایش Diff یا خلاصه تغییرات پیش از Apply برای فایل‌های حساس.
- [ ] JSON-007 — امکان Reset به مقدار پیش‌فرض و Restore نسخه قبلی با تأیید.
- [~] JSON-008 — جلوگیری از ذخیره کانفیگ نامعتبر یا ناقص و نگهداری آخرین نسخه معتبر.
- [ ] JSON-009 — تست Round-trip برای JSON شامل فیلدهای ناشناخته، آرایه‌ها، مقادیر Null و ساختارهای تو در تو.
- [ ] JSON-010 — تست اعتبارسنجی واقعی کانفیگ با Core متناظر پیش از اجرای Instance.

## 11. طراحی بصری، Theme و Responsive

- [ ] UI-001 — یکپارچه‌سازی رنگ‌ها از طریق Theme/Palette مرکزی؛ حذف رنگ‌های ثابت پراکنده از Widgetها.
- [ ] UI-002 — تم روشن: پس‌زمینه کارت، نوشته، توضیحات، حاشیه و Hover با کنتراست کافی و رنگ نوشته تیره.
- [ ] UI-003 — تم تیره: پس‌زمینه کارت قابل تشخیص از صفحه و رنگ نوشته روشن با کنتراست کافی.
- [ ] UI-004 — کارت‌ها در هر ردیف ابعاد کنترل‌شده و یکسان داشته باشند؛ ارتفاع و نسبت‌ها تصادفی یا وابسته به متن نباشند.
- [ ] UI-005 — رنگ کارت از زمینه صفحه به‌اندازه کافی متفاوت باشد، اما سطح سفید/بسیار روشن ناخواسته در تم تیره ایجاد نشود.
- [ ] UI-006 — رنگ عنوان، اعداد، متن فرعی، Badgeها، Border، Hover و Focus در هر دو تم هماهنگ باشد.
- [ ] UI-007 — محاسبه تعداد ستون‌ها بر اساس عرض واقعی فضای در دسترس و حداقل/حداکثر عرض کارت؛ نه صرفاً breakpointهای ثابت.
- [ ] UI-008 — جلوگیری از کشیدگی بیش از حد کارت در مانیتور عریض و فشردگی/Clip در پنجره کوچک.
- [ ] UI-009 — پشتیبانی از Resize زنده، High-DPI و Scaleهای مختلف.
- [ ] UI-010 — اسکرول عمودی برای محتوای زیاد و اجتناب از اسکرول افقی غیرضروری.
- [ ] UI-011 — بررسی ظاهر همه صفحات اصلی، Profile، Instance، Sidebar، Context Menu و Settings در هر دو تم.
- [ ] UI-012 — بررسی اجرای واقعی UI با اندازه‌های مختلف پنجره و ثبت نتیجه؛ Screenshot/Visual QA پیش از تأیید نهایی.

## 12. تست، کیفیت و مستندسازی

- [ ] QA-001 — افزودن تست واحد برای هر تغییر Domain/Repository و Migration.
- [~] QA-002 — تست Factoryهای Context Menu برای Entityها اضافه شد؛ تست تعاملی واقعی کلیک/Navigation/Drag & Drop/Refresh در UI و بررسی دستی دو Theme همچنان باقی است.
- [x] QA-003 — Build و Test suite روی Linux و Windows CI موفق؛ هر دو Core chain smoke نیز پاس شدند. شواهد: commit `7ddeaa8f`؛ run `46858976217` (2026-12-02).
- [~] QA-004 — Portable Linux AppImage/Directory و Windows ZIP ساخته شدند؛ CTest و اجرای Launcher پس از جابه‌جایی در CI موفق‌اند. اجرای دستی روی سیستم واقعی کاربر هنوز باقی است. شواهد: runs `46858976306` و `46858976255` (2026-12-02).
- [ ] QA-005 — تست باز و بسته‌کردن برنامه و ماندگاری Profile، Instance، Server، Pin، Chain و Settings.
- [ ] QA-006 — تست چند Instance هم‌زمان و عدم تداخل پورت/فایل/Process.
- [ ] QA-007 — تست خطاهای شبکه، Core ناموجود، کانفیگ نامعتبر، DB خطادار و قطع ناگهانی برنامه.
- [ ] QA-008 — بررسی مصرف RAM/CPU در تعداد زیاد Server، Profile و Instance.
- [x] QA-009 — اصلاح Architecture برای ثبت رابطه Profile/Instance، حفاظت از وابستگی‌های Server/Chain و smoke validation هر دو Core؛ commit `36c55e1` (2026-12-02).
- [~] QA-010 — Roadmap و Task Tracker برای Chain smoke و وضعیت مدل به‌روزرسانی شدند؛ همگام‌سازی کامل سایر بخش‌ها در ادامه کار باقی است (2026-12-02).
- [ ] QA-011 — ثبت تصمیم‌های معماری مهم در `docs/DECISIONS.md`.
- [ ] QA-012 — ثبت دستورهای Build، Test و Portable در مستندات پروژه.
- [ ] QA-013 — هر مرحله در Commit مستقل با پیام روشن روی `master` ثبت شود؛ هیچ مرحله‌ای بدون تست مربوطه Done نشود.
- [x] QA-014 — تست وضعیت Start/Stop/Restart، انتخاب فرمان Validation برای هر Core و حذف امن Process متوقف‌شده؛ Linux و Windows موفق، run `46906898033` (2026-12-02).
- [x] QA-015 — تست‌های Chain Resolver برای مسیر معتبر، Hop گمشده/تکراری/غیرفعال/تودرتو و Profile اشتباه و حفاظت Subscription در Linux و Windows موفق شدند (2026-12-02).
- [x] QA-016 — تست Parser جریان ترافیک sing-box برای داده معتبر، صفر، ناقص، fractional و خارج از محدوده و تست Config برای Controller محلی و Bearer secret در Linux و Windows موفق شدند (2026-12-02).
- [x] QA-017 — تست عدم هم‌پوشانی HTTP با پورت API مشتق‌شده، تداخل API بین Instanceها و Trigger پایگاه داده در Linux و Windows موفق شدند (2026-12-02).
- [x] QA-018 — تست Integration با چهار Xray واقعی به‌صورت هم‌زمان: شروع Processها، بررسی چهار Inbound مستقل، Stop All و آزادسازی Processها؛ Windows و Linux موفق شدند (2026-12-02).
- [x] QA-019 — اجرای واقعی sing-box در CI، ردکردن Bearer Token نامعتبر با HTTP 401 و دریافت/Parse نمونه از جریان `/traffic` با Token معتبر؛ Linux و Windows موفق شدند (2026-12-02).
- [x] QA-020 — Duplicate Profile تراکنشی با remap Subscription/Server/Chain ID و آزمون Rollback در صورت Chain خراب؛ Linux و Windows موفق شدند (2026-12-02).
- [x] QA-021 — انتقال ۵۱۲ KiB از HTTP Proxy محلی sing-box به سرور loopback با Direct outbound؛ بررسی پاسخ کامل و non-zero شدن Upload/Download در جریان `/traffic`؛ Linux و Windows موفق شدند (2026-12-02).
- [x] QA-022 — Core Manager فقط asset URLهای GitHub رسمی را می‌پذیرد، Redirectها را دستی دنبال می‌کند و مقصد هر Redirect را با allowlist CDN بررسی می‌کند؛ رد دامنه جعلی و user-info فریبنده؛ Linux و Windows موفق، run `46906898033` (2026-12-02).

---

## 13. ترتیب اجرای پیشنهادی و دروازه‌های تأیید

تسک‌ها باید به ترتیب وابستگی اجرا شوند. تغییرات بصری نباید قبل از تثبیت مدل داده باعث دوباره‌کاری شوند.

1. **مرحله A — بازبینی کد و مدل:** MODEL-001 تا MODEL-008. ابتدا وضعیت واقعی کد و Migrationها بررسی شود.
2. **مرحله B — مدل UI و Navigation:** DASH، PRFUI و NAV. Dashboard باید Instance-centric و صفحه Profile محدود به داده‌های همان Profile باشد.
3. **مرحله C — Context Menu:** CTX برای تمام سطوح و Entityها.
4. **مرحله D — Chain به‌عنوان Server:** CHAIN و سپس ASN؛ ساخت Chain از Add Server و نمایش در فهرست عادی Serverها.
5. **مرحله E — Pin و مرتب‌سازی:** PIN با ذخیره پایدار ترتیب.
6. **مرحله F — Settings و JSON:** SET و JSON.
7. **مرحله G — تم و Responsive:** UI در هر دو تم و اندازه‌های مختلف.
8. **مرحله H — تست و تحویل:** QA و مستندات.

### دروازه‌های تأیید کاربر
- [ ] GATE-001 — تأیید ساختار Dashboard و کارت‌های Instance در اجرای واقعی.
- [ ] GATE-002 — تأیید Profile page و Sidebar/زیرمنوها.
- [ ] GATE-003 — تأیید Context Menuها و عملیات راست‌کلیک.
- [ ] GATE-004 — تأیید ساخت Chain و نمایش/تخصیص آن مثل Server عادی.
- [ ] GATE-005 — تأیید Pin و Drag & Drop.
- [ ] GATE-006 — تأیید Settings، JSON Editor و تم روشن/تیره.
- [ ] GATE-007 — تأیید نهایی پس از Build، تست‌ها و اجرای Portable.

**قانون توقف:** تا وقتی کاربر ظاهر و رفتار یک مرحله را در اجرای واقعی تأیید نکرده، مرحله بعدی UI شروع نشود؛ اصلاح باگ‌های همان مرحله مجاز و لازم است.

---

## 14. ثبت تغییرات و تسک‌های جدید

### قالب افزودن تسک
برای هر درخواست جدید، یک شناسه یکتا بساز و این قالب را تکمیل کن:

```md
- [ ] NEW-XXX — عنوان کوتاه و دقیق.
  - هدف: ...
  - جزئیات: ...
  - وابستگی: ...
  - معیار پذیرش: ...
  - تست لازم: ...
```

### قالب ثبت تکمیل
پس از انجام واقعی تسک، همان مورد را به شکل زیر ثبت کن:

```md
- [x] NEW-XXX — عنوان تسک.
  - تکمیل: YYYY-MM-DD
  - Commit: <commit-sha>
  - تست: <دستور و نتیجه واقعی>
  - بررسی UI (در صورت نیاز): <تم/اندازه پنجره/نتیجه>
```

### شواهد CI — 2026-12-02
- Commit: `3311dc3a4046222e3fa8fd31e7e383420eb1b2b3`.
- اصلاح Includeهای JSON در `profile_repository.cpp` برای بررسی وابستگی Hopهای Chain هنگام Refresh اشتراک.
- Linux و Windows CI: Configure، Build، Test و اعتبارسنجی کانفیگ Chain با باینری Xray همگی موفق؛ run `46838442396`.
- Portable Linux: ساخت و بررسی خروجی موفق؛ run `46838442542`.
- Portable Windows: ساخت خروجی موفق؛ run `46838442411`.
- اجرای دستی UI، بررسی بصری تم‌ها و اجرای Portable پس از جابه‌جایی روی سیستم واقعی کاربر هنوز تأیید نشده است؛ بنابراین QA-004 فقط نیمه‌تمام ثبت شد.

### تاریخچه به‌روزرسانی
- 2026-12-03 — Context Menu و Proxy Chain: Factoryهای مشترک Instance/Profile/Server/Subscription، وضعیت‌سنجی زنده Actionها، تست‌های Context Menu، آرشیو نسخه‌دار Chain با remap وابستگی‌ها، حذف اتمیک Chain/Hop و محافظت از Instance/Subscription dependency اضافه شد. Linux/Windows build و tests و Xray/sing-box integration موفق؛ Portable Linux AppImage/Directory و Windows ZIP و smoke-test relocation موفق. CI `47043934867`, Portable Linux `47043934908`, Portable Windows `47043935534`, commit `a4aba3b4c627b58a3abbbef8d673e010461d4578`. QA تعاملی دستی و Gate تأیید بصری هنوز باز است.
- 2026-12-03 — Profile/Navigation: افزودن Empty State مستقل برای Server و Subscription، مدیریت حالت جست‌وجوی بدون نتیجه، پاک‌سازی ارجاع ویجت‌های Profile هنگام حذف، تست جداسازی Server/Subscription بین Profileها و اصلاح ناوبری Sidebar برای نمایش Instance فیلترشده؛ CI Linux و Windows و هر دو Portable موفق (commit `a02acce20e490fd6064f73532304dc806d89b263`; runs `47037513039`, `47037512088`, `47037512022`). QA بصری و تعاملی کاربر هنوز باقی است.
- 2026-12-02 — Dashboard: افزودن کنترل‌های مستقیم Start/Stop/Restart به کارت‌های Instance، اصلاح اعتبارسنجی زنده وضعیت Context Menu، افزودن Empty State با Create Instance، و گسترش تست‌های Grid برای تعداد Instance و عرض‌های Responsive؛ CI Linux/Windows و Portable در انتظار نتیجه، QA بصری در تم روشن/تیره باقی است.
- 2026-12-02 — شاخه `feat/sidebar-profile-navigation-chain-entry`: حذف منوی مستقل Servers از نوار بالا و Sidebar، انتقال Import Links به Add → Server، پایدارسازی وضعیت زیرمنوهای Profiles/Instances، اصلاح Highlight صفحه فعال و افزودن اعتبارسنجی دوباره Hopهای Proxy Chain؛ CI و تست تعاملی UI در انتظار اجرا.
- 2026-12-02 — ایجاد Master Task Tracker بر اساس Roadmap و Architecture موجود و الزامات جدید Dashboard، Profile، Sidebar، Context Menu، Chain، Pin، Instance Assignment، Settings، JSON Editor و Theme.
- 2026-12-02 — تأیید MODEL-001..008 و CORE-011/CHAIN-014 با تست‌های Repository، Migration و smoke validation واقعی Xray/sing-box؛ ثبت CI موفق برای Linux/Windows و Portable؛ اصلاح Architecture و Roadmap.
- 2026-12-02 — افزودن DASH-012 برای ابعاد ثابت و Responsive کارت‌ها، رنگ وابسته به Theme و تست واحد `dashboard_layout`؛ Linux/Windows CI، 17/17 تست و هر دو Portable Workflow موفق. تأیید بصری Dashboard همچنان در انتظار اجرای واقعی کاربر است.
- 2026-12-02 — اصلاح Refresh تکی Subscription، یکپارچه‌سازی وضعیت Actionهای Instance، اعتبارسنجی غیرهم‌زمان کانفیگ Xray/sing-box پیش از اجرا، لغو Validation با Stop/Restart، و حذف امن Process/فایل‌های Instance؛ تست‌های واحد جدید ثبت شدند، CI تغییرات جدید در انتظار بررسی است.
- 2026-12-02 — جلوگیری از شکستن Instance/Chain هنگام Refresh یا حذف Subscription؛ افزودن تأیید حذف Subscription و پشتیبانی Test All Tunnels از Proxy Chain با Core متناظر؛ تست‌های Repository و Resolver افزوده شدند، CI تغییرات جدید در انتظار بررسی است.
- 2026-12-02 — افزودن آمار ترافیک sing-box از جریان Clash API اختصاصی هر Instance، شمارنده تجمعی و نرخ لحظه‌ای؛ تست Parser و تنظیم Controller محلی افزوده شد، CI تغییرات جدید در انتظار بررسی است.
- 2026-12-02 — محافظت Clash API sing-box با Bearer secret تصادفی per-run، احراز هویت درخواست Traffic و جلوگیری از هم‌پوشانی پورت HTTP با API مشتق‌شده؛ تست‌های Config و Repository افزوده شدند.
\n- 2026-12-02 — CI run 46889142915 و PR #5 موفق و Merge شد: Build و CTest روی Windows/MSVC و Linux/GCC، اجرای چهار Xray واقعی هم‌زمان، اعتبارسنجی Chain با Xray و sing-box و تست‌های Port/Repository همگی موفق شدند.\n\n- 2026-12-02 — CI run 46892423730 و PR #6 موفق و Merge شد: Build و CTest روی Windows/MSVC و Linux/GCC (23 تست در هر دو)، اجرای چهار Xray هم‌زمان، API زنده sing-box با احراز هویت، Duplicate Profile اتمیک و Rollback Chain خراب همگی موفق شدند.\n\n- 2026-12-02 — CI run 46894202666 و PR #7 موفق و Merge شد: sing-box واقعی در Linux و Windows یک payload واقعی ۵۱۲ KiB را از HTTP inbound عبور داد و API زنده `/traffic` افزایش non-zero شمارنده‌ها را گزارش کرد؛ احراز هویت Bearer نیز تأیید شد.\n

- 2026-12-02 — PR #8 و CI run `46906898033` موفق و Merge شد: Build، ۲۳ تست، چهار Xray هم‌زمان، اعتبارسنجی Chain با Xray/sing-box و تست زنده API sing-box روی Linux و Windows موفق؛ دانلود Core به GitHub و CDNهای رسمی محدود و Redirectها به‌صورت دستی اعتبارسنجی شدند.


### 2026-12-04 — تکمیل تدریجی Settings و JSON Editor
- افزودن تنظیم پایدار برای تأیید عملیات مخرب و اعمال آن به حذف Instance، Profile و Server؛ پیش‌فرض ایمن روشن باقی می‌ماند.
- افزودن JSON syntax highlighting برای کلیدها، رشته‌ها، اعداد، literalها و علائم ساختاری در Raw Xray JSON و ویرایشگر DNS/Routing.
- SET-002/003/004/005/006/009/011 و JSON-002/003/004/005/008 صرفاً [~] هستند: بخشی از UI/رفتار در کد وجود دارد، اما پوشش کامل موارد Tracker، تست خودکار و تأیید اجرای واقعی هنوز تکمیل نشده است.
- تست build/CTest و Workflowهای این تغییرات هنوز از محیط فعلی قابل تأیید نیستند؛ هیچ موردی به [x] تغییر داده نشد.

- 2026-12-04 — ویرایشگر Raw Xray اکنون Syntax Highlighting دارد و قبل از Apply یک پنجره مقایسه Current/Proposed با قابلیت لغو نمایش می‌دهد؛ ویرایشگرهای DNS/Routing نیز Syntax Highlighting دارند. JSON-006 نیمه‌تمام است تا Diff واقعی خط‌به‌خط و تست تعاملی تأیید شود.


## 15. Authoritative QML redesign — source of truth and completion gate

The complete design contract is `docs/UI_IMPLEMENTATION_SPEC.md`. The user-supplied export dated 2026-12-04 contains 18 PNG artboards (`CoreDeck Redesign-png.zip`) and 18 HTML design pages plus `canvas.json` (`CoreDeck Redesign-project14050912.zip`). These are authoritative; do not replace them with a generic redesign. Preserve the original assets unchanged under `design/reference/` when imported. QML is the presentation technology; the artboards define the actual UI.

- [~] REDESIGN-001 — Import the original design package into `docs/design-reference/` without modification. Completed: all 18 HTML pages, `_runtime/`, package README and original `canvas.json` are checked in under `docs/design-reference/html/`; remaining: commit all 18 PNG screenshots under `docs/design-reference/artboards/` and verify the page/screenshot mapping. Keep this task open until both payloads are present.
- [~] REDESIGN-002 — Rebuild the app shell and shared Sidebar to match the supplied artboards exactly, including top bar, 240 px sidebar, focused-instance card, nav groups, spacing, typography, tokens, active states, and responsive collapse.
- [~] REDESIGN-003 — Match Dashboard, Instances, Profiles & Servers, Config Editor, Core Manager, Traffic Monitor, Logs, Settings, and Appearance pages to their corresponding HTML/PNG references.
- [~] REDESIGN-004 — Rebuild the Add Server flow as the specified modal stepper: Type → Parameters → Chain & review; include all 13 server types, per-type conditional fields, live validation, route preview, and generated outbound preview.
- [~] REDESIGN-005 — Match dark and light variants and all theme presets; all colours must come from centralized tokens and maintain required contrast.
- [~] REDESIGN-006 — Ensure every popup/menu is anchored to its invoking control and opens at the correct location; no menu or context menu may appear centered on the screen unless it is a centered modal by design.
- [~] REDESIGN-007 — Complete RTL Persian mirroring, keyboard navigation, focus indication, accessibility names, and responsive layouts at the specified breakpoints.
- [~] REDESIGN-008 — Remove/hide all obsolete global Servers navigation and legacy Widgets-only screens once equivalent QML screens are complete; servers remain inside each Profile's Manual/Subscription tabs.
- [~] REDESIGN-009 — Connect every QML control to the existing C++ backend; no placeholder action, toast-only fake operation, or visual-only control is accepted.
- [~] REDESIGN-010 — Add automated QML loading/component tests and interaction tests for navigation, dialogs, menus, theme switching, profile/server operations, chain creation/import/export, and instance actions.
- [~] REDESIGN-011 — Run portable launcher smoke tests on Linux and Windows after QML load; inspect every screen in dark/light and multiple window sizes before changing any redesign task to [x].

**Acceptance gate:** The UI redesign remains in progress until all pages and dialogs visually match the supplied references, all required interactions execute real backend operations, automated tests pass, and the portable application opens and remains running. Do not report the redesign complete based only on a successful C++ build or CTest.
