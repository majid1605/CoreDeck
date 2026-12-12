# وضعیت

## انجام شده
- رفع باگ‌های بک‌اند: وضعیت اجرای Instance هیچ‌وقت ثبت نمی‌شد و لاگ Core نوشته نمی‌شد
- رفع شروع‌نشدن Xray با سرورهای TLS (گزینه‌ی allowInsecure در Xray جدید حذف شده)
- Chain واقعی: هاپ خروجی اول در outbounds و dialerProxy برای هاپ‌های قبلی
- تنظیمات هر Instance مثل v2rayN: Listen، کاربر/رمز، UDP، Sniffing، Mux، Domain strategy، DNS (hosts و servers)، قوانین Routing با port/network/inboundTag، preset از کانفیگ v2rayN
- پروتکل‌های WireGuard، SSH، ShadowTLS؛ TUN با sing-box؛ System Proxy در GNOME و KDE

## باقی‌مانده
- TUN به cap_net_admin نیاز دارد و راه‌اندازی خودکارش را ننوشته‌ام
- DNS سفارشی فعلاً فقط روی Xray اعمال می‌شود
- Mux فقط برای Xray، Stats API/Metrics، سیاست‌های policy
- آپدیت اشتراک از طریق پروکسی و User-Agent
- IP و کشور خروجی، تعداد اتصال‌ها، تاریخچه‌ی ترافیک، فارسی/RTL
