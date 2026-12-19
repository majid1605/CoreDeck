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

В Builder уже есть ограниченные пути MASQUE/WARP, XHTTP и параметров AmneziaWG, доступные через sing-box-lx; регистрация WARP identity и точное определение Build Tag ещё не завершены. Текущий WireGuard — userspace endpoint, а не системный TUN. Менеджера глобального TUN и полного жизненного цикла kill switch пока нет.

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

## 4. WARP и MASQUE средствами CoreDeck

CoreDeck не управляет отдельными VPN/Proxy-клиентами вроде Aether, Lantern или Psiphon как runtime или hop цепочки. Единственным исполняемым движком остаётся выбранное ядро. Регистрация WARP identity, поиск Endpoint, проверка соединения, выбор маршрута, безопасное хранение и управление жизненным циклом реализуются внутри CoreDeck.

WARP Manager реализует регистрацию устройства, генерацию P-256, проверку публичного ключа Endpoint, получение Endpoint и IP-префиксов, Refresh, обновление License и удаление устройства. API-запросы могут проходить через SOCKS выбранного Instance или Tor. Регистрация требует явного согласия с условиями Cloudflare.

**Ограничение API:** используется consumer endpoint \`api.cloudflareclient.com/v0a4471\`. Он не опубликован как стабильный версионированный публичный API; изменения на стороне Cloudflare могут нарушить регистрацию. Это не API Cloudflare One/Zero Trust.

**Защита ключа:** аккаунт шифруется AES-256-GCM. Ключ хранится в Linux Secret Service через \`secret-tool\`, в Windows DPAPI текущего пользователя и в macOS Keychain с \`kSecAttrAccessibleWhenUnlockedThisDeviceOnly\`. Ключ macOS не синхронизируется через iCloud Keychain. При недоступности системного хранилища регистрация завершается ошибкой; локального plaintext fallback нет. Файлы аккаунта и ключа исключены из обычных Backup.

- Профиль хранит только маркер \`warpManaged\`; секреты передаются Builder при генерации временной MASQUE-конфигурации.
- MASQUE H2/H3 проверяется выбранным sing-box-lx Core; параметры должны соответствовать его точной Schema.
- AmneziaWG и XHTTP требуют совместимой версии и Build Tag sing-box-lx.
- Не добавлять Aether/Lantern/Psiphon как runtime или внешний Chain Hop.

Файлы WireGuard/AmneziaWG \`.conf\` импортируются с поддержкой нескольких Peer и явным выбором Standard WireGuard, AWG 2.0 или AWG 3.x. Ключи, CIDR, Endpoint и несовместимые поля проверяются до атомарного сохранения. DNS из файла выводится как предупреждение и настраивается в сетевых параметрах Profile.

**Поколения AmneziaWG:** AWG 1.x текущим runtime не поддерживается; поля только для 3.x отклоняются в профиле 2.0. Выбор sing-box-lx пока глобальный, а не индивидуальный для каждого Instance.

**Автоматический выбор:** Auto Select активно проверяет совместимые серверы через выбранное ядро Instance и реальный Tunnel, повторно проверяет пять лучших кандидатов и учитывает задержку, историю успешных проверок и Jitter. Последний успешный маршрут хранится отдельно для Profile и Fingerprint сети. Независимые DNS/TLS/UDP-пробы, автоматическое измерение пропускной способности и автоматическое восстановление после обрыва ещё не завершены.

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
- Реализовать управление WARP identity, поиск Endpoint, проверку data plane и выбор соединения непосредственно в CoreDeck.
- Добавить модели WARP/MASQUE и AWG с сохранением неизвестных полей.
- Оставить Xray adapter для специфичных функций Xray.
- Реализовать Global TUN как отдельный сервис с одним владельцем и rollback.
- Разместить DNS/routing/leak diagnostics в C++, а не в QML.

## 9. Критерии готовности

Round-trip тесты форматов; проверка конфигурации реальным бинарным файлом; понятные ошибки для отсутствующего build tag; integration tests с реальным трафиком (без заявления об успешном запуске без результата); закрытые права на identity; редактирование логов от секретов; loopback-only SOCKS; проверки DNS/IPv4/IPv6 при старте, reconnect, ошибке и остановке; запрет двух одновременных Global TUN; rollback при ошибке; полные руководства на четырёх языках.

## 10. Источники

- [L×Box](https://github.com/Leadaxe/LxBox), [протоколы](https://github.com/Leadaxe/LxBox/blob/main/docs/PROTOCOLS.md), [ядро](https://github.com/Leadaxe/LxBox/blob/main/docs/KERNEL.md)
- [sing-box-lx](https://github.com/Leadaxe/sing-box-lx), [AmneziaWG техническое описание](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/amneziawg-explained.md)
- [AmneziaWG](https://docs.amnezia.org/documentation/amnezia-wg/)
- [Hysteria 2](https://www.hy2.io/docs/advanced/Full-Client-Config/)
- [sing-box Outbound](https://sing-box.sagernet.org/en/docs/configuration/outbound/)
- [RFC 9298 CONNECT-UDP](https://www.rfc-editor.org/rfc/rfc9298), [RFC 9484 CONNECT-IP](https://www.rfc-editor.org/rfc/rfc9484)
- [Cloudflare WARP](https://developers.cloudflare.com/warp-client/warp-modes/)
- [OONI: Россия](https://ooni.org/post/2024-russia-report/), [USENIX 2025: QUIC в Китае](https://www.usenix.org/conference/usenixsecurity25/presentation/zohaib), [Paderborn: SNI/QUIC](https://upb-syssec.github.io/blog/2025/quic-china/), [OONI: Китай](https://ooni.org/post/2023-china-blocks-ooni/), [OONI: анализ отключений и блокировок в Иране в 2022 году](https://ooni.org/documents/OONI-Iran-multi-stakeholder-report.pdf), [IEEE S&P 2025: SNI-фильтрация TLS в Китае и Иране](https://censorbib-papers.t3.tigrisfiles.io/Niere2025a.pdf)
