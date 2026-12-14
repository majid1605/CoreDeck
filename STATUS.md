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
