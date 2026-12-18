# وضعیت CoreDeck — 2026-12-14

## وضعیت مخزن
- مخزن مرجع: https://github.com/majid1605/CoreDeck
- شاخه فعال: `master` (تنها شاخه؛ شاخه جانبی ایجاد نشود).
- آخرین Commit بررسی‌شده: `e0dd836fbffdef4e50d79573e9d7d28e6294cea2`.
- چهار Workflow آخر (Linux CI، Windows CI، Linux Portable، Windows Portable) همگی موفق هستند.

## قابلیت‌های پیاده‌سازی‌شده در کد فعلی
- رابط کاربری Qt Quick/QML؛ بدون وابستگی به Qt Widgets.
- Instanceهای مستقل Xray و sing-box با پورت‌های مستقل، پروفایل/سرور انتخابی، Start/Stop/Restart و Start All/Stop All.
- ایجاد Instance با UUID برگشتی از Backend؛ تخصیص خودکار پورت در صورت خالی بودن فیلد؛ نگه‌داشتن دیالوگ هنگام شکست ایجاد.
- Profileها، Serverها، Subscriptionها، Chainها، Import/Export و وابستگی‌های SOCKS.
- تولید و اعتبارسنجی کانفیگ Xray و sing-box، ویرایش JSON، Core Manager و مدیریت مسیر Coreهای خارجی.
- تست TCP، تست واقعی تونل از طریق پراکسی و تست سرعت HTTP از مسیر Instance.
- Tor به‌صورت سرویس مستقل و singleton، با صفحه QML جدا، تنظیمات، Bridge manager/scanner، Smart Connect، New Identity، لاگ و SOCKS/HTTP endpoint.
- وابستگی Instance/Chain به SOCKS سرویس Tor یا Instance دیگر، با تشخیص چرخه و جلوگیری از fallback مستقیم.
- Portable packaging، ذخیره‌سازی SQLite، داده‌های مستقل Instance و Backup/Restore.

## مواردی که هنوز تأیید نهایی نشده‌اند
- اجرای دستی Portable روی Arch Linux + Hyprland و بررسی واقعی ایجاد/ویرایش/اجرای Instanceها.
- تست زنده Tor با باینری واقعی، Bridge و pluggable transport، Bootstrap صددرصد، Exit IP و New Identity.
- تست عملی Chain وابسته به Tor و رفتار توقف وابستگی‌ها.
- تطبیق بصری تمام صفحات و دیالوگ‌ها با artboardها و HTMLهای مرجع، از جمله RTL، تم روشن/تیره، منوهای متصل به کنترل و Context Menuها.
- تست کارایی و مصرف RAM در اجرای طولانی و بررسی freezeهای گزارش‌شده.

## قانون گزارش‌دهی
موفقیت CI به‌تنهایی به معنی تأیید اجرای واقعی یا تکمیل بصری UI نیست. هیچ موردی پیش از تست مربوطه «کامل» اعلام نشود. گزارش جزئیات هر مرحله فقط به انتهای `REPORT.md` اضافه شود.


## الزامات جدید ثبت‌شده — 2026-12-14

### سقف منابع Build
- هیچ دستور Build پیشنهادی/مستندی نباید بیش از 4 GiB حافظه مصرف کند.
- Build باید تک‌پردازشی باشد (`--parallel 1`) و با اولویت پایین CPU و I/O اجرا شود.
- محدودیت سخت حافظه: `MemoryHigh=3G` و `MemoryMax=4G`؛ در صورت نبودن user memory controller، اجرای جایگزین باید همچنان تک‌پردازشی و کم‌اولویت بماند و هرگز سقف بالاتر از 4G پیشنهاد نشود.

### دریافت اختیاری Tor و Pluggable Transports
- Tor و ابزارهای انتقال نباید به‌صورت اجباری داخل بسته CoreDeck باندل شوند؛ کاربر باید بتواند خودش آن‌ها را دریافت و مسیر فایل اجرایی را در تنظیمات Tor معرفی کند.
- UI باید دو مسیر روشن داشته باشد: (۱) استفاده از Tor نصب‌شده سیستم/مسیر دستی، (۲) راهنمای دریافت Tor Expert Bundle رسمی شامل tor و transport binaryها.
- منبع اصلی: https://www.torproject.org/download/tor/ . راهنمای رسمی Bridge/Transport: https://support.torproject.org/little-t-tor/circumvention/using-bridges/ . برای Arch Linux مسیر ساده، بسته رسمی `tor` از مخازن Arch (`sudo pacman -S tor`) است؛ برای obfs4/Snowflake/WebTunnel در صورت نیاز به transport executable، Expert Bundle رسمی و فایل `lyrebird` معرفی شود. دانلود/نصب بدون رضایت کاربر انجام نشود؛ نسخه، معماری، checksum/signature و مسیر انتخابی نمایش داده شود.
- CoreDeck باید executableهای موجود را تشخیص دهد، اما مسیر دستی و اعتبارسنجی نسخه/قابلیت نیز لازم است. نبود transport binary نباید مانع استفاده از Tor عادی یا transportهای در دسترس شود.

### Bridge Manager — جدول، فیلتر و انتخاب چندتایی
- Bridgeها در جدول واقعی با ستون‌های انتخاب، نام/شناسه، فناوری/Transport، آدرس و پورت (در صورت وجود)، وضعیت آخرین تست، latency، زمان تست و منبع نمایش داده شوند.
- انتخاب چندتایی با checkbox و Select all روی نتایج فیلترشده لازم است؛ افزودن چند Bridge انتخاب‌شده به لیست فعال باید با یک عمل انجام شود.
- فیلتر فناوری حداقل شامل obfs4، WebTunnel، Snowflake و meek (در صورت پشتیبانی runtime) باشد. اسکن فقط روی فناوری انتخاب‌شده اجرا شود؛ امکان انتخاب چند فناوری نیز وجود داشته باشد.
- فیلتر وضعیت (untested/working/failed/timeout)، مرتب‌سازی latency و زمان آخرین تست، جست‌وجو، توقف اسکن و نمایش progress لازم است.
- برای هر ردیف latency قابل مشاهده باشد. روش سنجش باید دقیق و صریح باشد: TCP connect/handshake latency برای Bridgeهای دارای endpoint؛ و در صورت امکان، زمان اتصال/Bootstrap واقعی از مسیر Tor. ICMP به‌تنهایی معیار قابل اتکا نیست و نباید به‌عنوان ping قطعی گزارش شود. نوع سنجش در UI مشخص شود و مقدارهای اندازه‌گیری‌نشده N/A باشند.
- اسکن نباید هم‌زمان بی‌رویه اتصال ایجاد کند؛ concurrency و timeout محدود و قابل تنظیم باشند تا RAM/CPU/شبکه تحت فشار قرار نگیرد.

### معیار پذیرش
- کاربر بتواند فقط Bridgeهای یک transport را فیلتر و اسکن کند، چند نتیجه را انتخاب و یکجا اضافه کند.
- جدول پس از اسکن و restart داده‌های آخرین نتیجه را نگه دارد؛ نتیجه قدیمی با timestamp مشخص شود.
- تست‌های واحد برای parser انواع Bridge، تشخیص transport، انتخاب چندتایی/فیلتر و latency timeout اضافه شوند؛ UI QML و Backend واقعی هم‌زمان تکمیل شوند.


## اجرای Build با سقف سخت ۴ گیگابایت
- اسکریپت `scripts/build-limited.sh` اضافه شد. این اسکریپت Build را در systemd scope با `MemoryHigh=3G` و `MemoryMax=4G`، اولویت پایین CPU/I/O و `--parallel 1` اجرا می‌کند.
- اگر systemd-run در دسترس نباشد، اسکریپت fail-closed می‌کند و Build بدون محدودیت را اجرا نمی‌کند.
