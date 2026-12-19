# Руководство по расширенным сетевым функциям CoreDeck

**Статус:** исследование и спецификация интеграции. Запланированные функции не следует считать уже реализованными.

## 1. Принципы

Обход сетевых ограничений нельзя свести к одной кнопке. Методы фильтрации в Иране, России и Китае меняются в зависимости от провайдера, мобильной/фиксированной сети, назначения, времени и протокола. Поэтому CoreDeck должен проверять реальный трафик, а не только TCP connect, ICMP ping или успешный handshake.

Приложение должно отдельно показывать доступность узла, установление туннеля, работу DNS, передачу данных и внешний IP. Автоматический выбор должен быть ограниченным, проверяемым и объяснимым. Никакой режим не гарантирует обход блокировок или анонимность.

## 2. Что уже есть в CoreDeck

В текущем исходном коде master реализованы:
- отдельные процессы Xray и sing-box для Instance;
- VLESS/REALITY и TLS/transport настройки через Xray;
- Hysteria2, TUIC, AnyTLS, NaiveProxy, ShadowTLS, Shadowsocks, SSH и userspace WireGuard Endpoint через sing-box;
- разбор ссылок Hysteria2 и port hopping;
- TLS fragmentation для Xray и TCP/TLS fragmentation для sing-box;
- DNS/routing для каждого Instance и цепочки с несколькими переходами;
- локальные SOCKS/HTTP прокси.

Полноценные MASQUE/WARP и AmneziaWG пока не представлены как отдельные возможности Registry и Builder. Текущий WireGuard — userspace endpoint, а не системный TUN. Менеджера глобального TUN и полного жизненного цикла kill switch пока нет.

## 3. Протоколы и ограничения

### VLESS + REALITY

REALITY используется вместе с VLESS и не является отдельным VPN-движком. UUID, SNI/server name, public key, short ID, fingerprint, flow и transport должны сохраняться без потерь. Некорректная конфигурация должна отклоняться до запуска.

Поддержка новых расширений Xray зависит от версии и сборки ядра. sing-box-lx заявляет совместимость с современным REALITY, включая hybrid key share X25519MLKEM768. Это необходимо проверять на выбранном бинарном файле; неизвестные поля нельзя молча удалять. TLS fragmentation относится к TCP/TLS и не работает как аналогичный механизм для QUIC. ECH, fingerprint и fragmentation — разные функции, ни одна не гарантирует соединение.

### Hysteria 2

Hysteria 2 работает поверх QUIC/UDP. Salamander маскирует QUIC datagrams; Gecko в совместимых реализациях дополнительно фрагментирует и дополняет handshake. Эти режимы не превращают Hysteria2 в TCP. При полном запрете UDP они не решат проблему.

CoreDeck уже разбирает ссылки Hysteria2 и формирует sing-box outbound, включая port hopping. Набор поддерживаемых режимов obfuscation нужно проверять по версии ядра. Нельзя показывать Gecko, если установленный движок его не поддерживает.

### AmneziaWG

AmneziaWG меняет внешние характеристики пакетов WireGuard, сохраняя криптографическую основу WireGuard. Это не новый шифр и не средство анонимизации. Версии клиента и сервера должны совпадать, а параметры маскировки — соответствовать друг другу.

Семейства версий:
- 1.x: junk packets, padding и замена типов сообщений;
- 2.0: decoy packets и диапазоны значений для имитации;
- 3.x: защита заголовков, padding данных и вариативность временных интервалов.

Обычный sing-box не содержит AWG-реализацию форка. sing-box-lx добавляет её в WireGuard за build tag `with_awg`. Если tag отсутствует, конфигурация должна завершаться понятной ошибкой, а не незаметно переходить на обычный WireGuard.

### MASQUE

MASQUE — семейство механизмов:
- CONNECT-UDP (RFC 9298) передаёт UDP через HTTP;
- CONNECT-IP (RFC 9484) передаёт IP-пакеты и позволяет строить IP-туннель;
- обычный HTTP CONNECT — TCP-прокси и сам по себе не является MASQUE.

Cloudflare WARP использует CONNECT-IP. HTTP/3 работает поверх QUIC/UDP, HTTP/2 — поверх TCP/TLS. В профиле нужно явно указывать тип CONNECT и HTTP-версию.

SNI — это имя TLS-сервера, а не универсальный переключатель обхода DPI. Произвольный чужой домен может нарушить проверку сертификата, pinning или маршрутизацию сервиса. По умолчанию следует использовать SNI провайдера/движка; ручное изменение должно сопровождаться проверкой и предупреждением.

## 4. WARP: два способа интеграции

### Aether как отдельный сервис

CluvexStudio Aether — Rust-движок WARP в userspace. Для Linux доступны сборки x86_64, ARM64 и ARMv7, включая glibc и static musl. Он не требует VPN-драйвера ядра и предоставляет локальный SOCKS5. Поддерживаются MASQUE через HTTP/3 и HTTP/2, WireGuard, поиск Endpoint, проверка data plane, дополнительная обфускация, routing rules и upstream proxy.

Предлагаемый сценарий:
1. Найти или по явному действию пользователя установить проверенный внешний бинарный файл.
2. Создать отдельный закрытый каталог для WARP identity.
3. Запустить процесс с SOCKS bind только на loopback.
4. Контролировать процесс и проверять реальный HTTP-трафик через SOCKS.
5. Разрешить использовать локальный SOCKS как hop в цепочке CoreDeck.

SOCKS Aether не имеет аутентификации, поэтому он должен слушать только loopback. Файлы identity содержат секреты и требуют ограниченных прав доступа. По умолчанию нельзя открывать listener в LAN. Aether распространяется под AGPL-3.0-only и имеет отдельную политику товарного знака. Следует использовать его как необязательный внешний executable, не копировать код в MIT-приложение и не распространять бинарный файл без отдельной проверки лицензии и контрольных сумм.

### sing-box-lx как нативный MASQUE outbound

L×Box использует собственный форк sing-box-lx. В документации форка указаны MASQUE/WARP outbound, AmneziaWG 2.0/3.x, совместимость с современным Xray REALITY, XHTTP, DNS groups, routing и detours/chains.

В ветке 1.14 WARP outbound использует зарегистрированную ECDSA P-256 identity: private key, pin публичного ключа сервера и выданные IPv4/IPv6 адреса. Используются профиль `cloudflare` и `vhttp=h3` или `h2`. В этом режиме ядро само не регистрирует WARP-устройство: это должна сделать клиентская программа. Private key нельзя записывать в обычные логи или экспортировать по умолчанию.

**Предупреждение о версиях:** sing-box-lx 1.14.9-lx.56 указан как стабильный релиз. 1.15.0-lx.1-rc.5 — prerelease с изменённой схемой `masque-client`; старые поля `profile/private_key/public_key` для этого типа больше не загружаются. Схемы 1.14 и 1.15 нельзя смешивать. Начальную интеграцию CoreDeck следует привязать к одной стабильной ветке, а схему 1.15 добавить отдельно после стабилизации.

### Разделение ролей

- Aether: регистрация WARP, поиск Endpoint, выбор H2/H3 и Smart Auto; локальный SOCKS можно использовать как hop.
- sing-box-lx: нативный WARP/MASQUE outbound внутри профиля/цепочки, AmneziaWG и интеграция с текущими профилями.
- Обычный sing-box: стандартные протоколы; MASQUE/AWG показываются только после проверки возможностей конкретного бинарного файла.

## 5. Интеллект выбора соединения

Алгоритм должен:
1. Собрать доступные кандидаты и Endpoint.
2. Выполнить ограниченные параллельные probes с отменой и лимитом на host.
3. Проверить handshake туннеля.
4. Передать HTTP-запрос через туннель и проверить ответ.
5. Измерить latency, устойчивую скорость, потери, тайм-ауты и стабильность reconnect.
6. Ранжировать только успешные маршруты, показывая протокол, TCP/UDP, HTTP-версию и время последнего теста.
7. Сохранять последний рабочий маршрут для данной сети и перепроверять его после смены сети.
8. Использовать только совместимый fallback. Например, H3 → H2 подходит для MASQUE; Hysteria2 не превращается в TCP без выбора другого протокола.

TCP connect time не равен задержке туннеля; handshake не доказывает передачу данных; speed test не гарантирует будущую скорость.

## 6. DNS и защита от утечек

DNS Routing должен поддерживать DNS для правил по домену, суффиксу, IP/CIDR, протоколу и области сети. DNS-запросы для proxy-направлений должны идти через правильный tunnel/detour. Зашифрованные DNS-протоколы показываются только при реальной поддержке ядра. Нужно исключить bootstrap loops и явно задать безопасный bootstrap resolver.

Проверки утечек должны охватывать IPv4, IPv6, DNS через физический интерфейс, startup/reconnect/shutdown и очистку routes/firewall после аварийного завершения.

Kill switch требует транзакционного управления состоянием и rollback. Если туннель не запустился, предыдущие routes и firewall должны быть восстановлены. В строгом режиме приложение должно fail closed, а не переключаться незаметно на прямой доступ.

## 7. Proxy и Global TUN

Proxy Mode направляет только приложения, использующие локальный SOCKS/HTTP CoreDeck. Global TUN меняет системную маршрутизацию IP-трафика. Текущий userspace WireGuard endpoint CoreDeck не является системным TUN.

Для Global TUN нужен отдельный Linux network service: интерфейс, routes, policy routing, DNS, nftables/firewall и rollback. Только один Instance может владеть Global TUN одновременно; другие Instance продолжают работать в Proxy Mode и могут быть hop при корректной схеме маршрутизации.

UI должен отдельно показывать Proxy active, TUN active, default route redirected и DNS protected. Изменение цвета кнопки не подтверждает реальную работу.

## 8. Архитектура CoreDeck

- Сохранить независимость доменной модели от движка.
- Хранить версионируемые capabilities каждого executable: версия, build tags, протоколы, transport, security modes и features.
- Добавить отдельный sing-box-lx provider в Core Manager с проверкой SHA-256 и native config checker.
- Добавить Aether Service Manager как необязательный внешний runtime.
- Добавить модели WARP/MASQUE и AWG с сохранением неизвестных полей.
- Оставить Xray adapter для специфичных функций Xray.
- Реализовать Global TUN как отдельный сервис с одним владельцем и rollback.
- Разместить DNS/routing/leak diagnostics в C++, а не в QML.

## 9. Критерии готовности

Round-trip тесты форматов; проверка конфигурации реальным бинарным файлом; понятные ошибки для отсутствующего build tag; integration tests с реальным трафиком (без заявления об успешном запуске без результата); закрытые права на identity; редактирование логов от секретов; loopback-only SOCKS; проверки DNS/IPv4/IPv6 при старте, reconnect, ошибке и остановке; запрет двух одновременных Global TUN; rollback при ошибке; полные руководства на четырёх языках.

## 10. Источники

- [Aether](https://github.com/CluvexStudio/Aether), [полное руководство](https://github.com/CluvexStudio/Aether/blob/main/Docs/DOCS.en.md), [политика товарного знака](https://github.com/CluvexStudio/Aether/blob/main/TRADEMARK.md)
- [L×Box](https://github.com/Leadaxe/LxBox), [протоколы](https://github.com/Leadaxe/LxBox/blob/main/docs/PROTOCOLS.md), [ядро](https://github.com/Leadaxe/LxBox/blob/main/docs/KERNEL.md)
- [sing-box-lx](https://github.com/Leadaxe/sing-box-lx), [AmneziaWG техническое описание](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/amneziawg-explained.md)
- [AmneziaWG](https://docs.amnezia.org/documentation/amnezia-wg/)
- [Hysteria 2](https://www.hy2.io/docs/advanced/Full-Client-Config/)
- [sing-box Outbound](https://sing-box.sagernet.org/en/docs/configuration/outbound/)
- [RFC 9298 CONNECT-UDP](https://www.rfc-editor.org/rfc/rfc9298), [RFC 9484 CONNECT-IP](https://www.rfc-editor.org/rfc/rfc9484)
- [Cloudflare WARP](https://developers.cloudflare.com/warp-client/warp-modes/)
- [OONI: Россия](https://ooni.org/post/2024-russia-report/), [USENIX 2025: QUIC в Китае](https://www.usenix.org/conference/usenixsecurity25/presentation/zohaib), [Paderborn: SNI/QUIC](https://upb-syssec.github.io/blog/2025/quic-china/), [OONI: Китай](https://ooni.org/post/2023-china-blocks-ooni/), [OONI: анализ отключений и блокировок в Иране в 2022 году](https://ooni.org/documents/OONI-Iran-multi-stakeholder-report.pdf), [IEEE S&P 2025: SNI-фильтрация TLS в Китае и Иране](https://censorbib-papers.t3.tigrisfiles.io/Niere2025a.pdf)
