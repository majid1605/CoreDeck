pragma Singleton
import QtQuick
import CoreDeck

// Adapter between the UI and the C++ ApplicationController (context property "coreDeck")
QtObject {
    id: app
    signal newInstanceRequested()
    signal newServerRequested()
    signal newProfileRequested()
    signal aboutRequested()
    signal fullScreenRequested()
    signal instanceSettingsRequested(string instId)
    signal serverEditRequested(string profId, string serverId)
    signal clipboardRequested(string profId)
    signal fileRequested(string profId)
    signal wireGuardImportRequested(string profId, string content, string sourceName)
    signal infoRequested(string title, string body)
    signal confirmRequested(string title, string body, var action)

    property string activeView: "dashboard"
    property string activeSettingsTab: "General Settings"
    property string logLevelFilter: "ALL"
    property string logSearchText: ""
    property string serverSearchText: ""
    property string globalSearchText: ""
    property string editingInstanceId: ""
    property string selectedProfileManageId: ""
    property string targetProfileId: ""
    property bool sidebarCollapsed: false
    property bool compactLayout: false
    property int revision: 0
    property int logTick: 0
    property int statsTick: 0
    property string openProfileId: ""
    property string progress: ""
    property bool favoriteNext: false
    readonly property var activeConnections: []

    // Responsive: collapse sidebar on narrow windows
    function checkResponsive(width) {
        sidebarCollapsed = width < 1080
        compactLayout = width < 760
    }


    property Connections backend: Connections {
        target: coreDeck
        function onUiDataChanged() { app.revision++; app.progress = coreDeck.testProgressFromUi() }
        function onLogMessage(message, level) { app.logTick++ }
        function onOperationCompleted(success, message) {
            // Confirm successful persistence/actions as well as failures.
            // Several dialogs close immediately after invoking the backend;
            // this is the durable user-visible acknowledgement.
            app.infoRequested(success ? "Completed" : "Operation failed", message)
        }
    }

    function instanceCardColor(instanceId) {
        try {
            const value = fileReader.value("instanceColor." + instanceId, "") || ""
            return /^#[0-9a-fA-F]{6}$/.test(String(value)) ? String(value) : ""
        } catch (e) { return "" }
    }

    function coreName(c) { return c === "xray" ? "Xray" : (c === "singbox" ? "sing-box" : (c === "concord" ? "Concord" : (c === "tor" ? "Tor" : (c === "warp" ? "WARP" : "External")))) }
    function gb(bytes) { return (Number(bytes || 0) / 1073741824).toFixed(2) + " GB" }

    readonly property var instancesData: {
        revision; statsTick
        return coreDeck.instances.filter(i => i.core !== "tor").map(i => ({ id: i.id, name: i.name, core: coreName(i.core), socksPort: i.socksPort, httpPort: i.httpPort,
            running: i.running, profileId: i.profileId, activeServerId: i.serverId, autoStart: i.autoStart, lastActiveServer: true,
            logLevel: i.logLevel, routingRules: i.routingRules || "[]", options: i.options || "{}", dns: i.dns || "{}", cpuPct: i.state, memMb: "—", up: Number(i.uploadTotal), down: Number(i.downloadTotal),
            totalUpGb: gb(i.uploadTotal), totalDownGb: gb(i.downloadTotal), dashboardColor: instanceCardColor(i.id) }))
    }
    readonly property var torServiceData: {
        revision; statsTick
        const t = coreDeck.torService
        return { id: String(t.id || ""), name: "Tor", core: "tor", enabled: !!t.enabled,
            socksPort: Number(t.socksPort || 0), httpPort: Number(t.httpPort || 0),
            running: !!t.running, state: t.state || "Stopped", autoStart: !!t.autoStart,
            torBootstrapPercent: Number(t.bootstrapPercent || 0), torBootstrapped: !!t.bootstrapped,
            options: t.options || "{}", up: Number(t.uploadTotal || 0), down: Number(t.downloadTotal || 0),
            dashboardColor: instanceCardColor("tor-service"), serviceId: String(t.id || "") }
    }
    readonly property var dashboardTorData: {
        const t = torServiceData
        return Object.assign({}, t, { id: "tor-service", name: "Tor", core: "Tor",
            dashboardColor: t.dashboardColor || "#8B5CF6" })
    }
    readonly property var warpServiceData: {
        revision; statsTick
        const w = coreDeck.warpStatusFromUi()
        return { id: String(w.serviceId || ""), name: "WARP", core: "warp", enabled: !!w.serviceEnabled,
            socksPort: Number(w.serviceSocksPort || 0), httpPort: Number(w.serviceHttpPort || 0),
            running: !!w.serviceRunning, state: w.serviceState || "Stopped", autoStart: !!w.serviceAutoStart,
            exitIp: String(w.exitIp || ""), exitCountry: String(w.exitCountry || ""),
            up: Number(w.uploadTotal || 0), down: Number(w.downloadTotal || 0),
            dashboardColor: instanceCardColor("warp-service") || "#7C3AED" }
    }
    readonly property var dashboardWarpData: warpServiceData

    // Server lists are loaded only when a screen actually reads them.
    function mapServerRows(rows) {
        return rows.map(s => {
            let settings = {}
            try { settings = JSON.parse(s.settingsJson || "{}") } catch (e) {}
            const upstreamId = String(settings.coreDeckInstanceId || "")
            const warpManaged = settings.warpManaged === true
            const upstream = upstreamId ? (coreDeck.instances.find(i => String(i.id) === upstreamId) || (String(coreDeck.torService.id || "") === upstreamId ? coreDeck.torService : null) || (warpServiceData.enabled && warpServiceData.id === upstreamId ? warpServiceData : null)) : null
            return {
                id: s.id, name: s.name, proto: s.type,
                addr: warpManaged ? "Cloudflare WARP · managed" : (upstreamId ? (upstream ? "Instance SOCKS · " + upstream.name + ":" + upstream.socksPort : "Missing Instance reference") : s.endpoint),
                host: warpManaged ? "Cloudflare" : (upstreamId ? "127.0.0.1" : s.address),
                port: warpManaged ? 443 : (upstream ? upstream.socksPort : s.port),
                upstreamId: upstreamId,
                upstreamName: upstream ? upstream.name : "",
                upstreamCore: upstream ? coreName(upstream.core) : "",
                tcp: s.latency, real: s.realLatency, speed: s.downloadMbps,
                tcpResult: s.tcpResult, realResult: s.realResult, speedResult: s.speedResult,
                tcpStatus: s.tcpTestStatus, realStatus: s.realTestStatus, speedStatus: s.speedTestStatus,
                lastTested: s.lastTestedLabel,
                net: s.protocol === "chain" ? s.serverIds.length + " hops" : s.transportSecurity,
                hops: s.serverIds, pinned: s.pinned, favorite: s.pinned,
                subId: String(s.subscriptionId || "").replace(/^[{0-]*}?$/, ""),
                result: s.lastResult, ping: s.latency, enabled: s.enabled, status: s.testStatus
            }
        })
    }
    function loadServers(id) {
        return mapServerRows(coreDeck.getProfileServers(id))
    }

    readonly property var profilesData: {
        revision
        const out = {}
        let allServersByProfile = null
        for (const p of coreDeck.profiles) {
            const hasSubscription = !!p.firstSubscriptionId
            const entry = { name: p.name, count: Number(p.serverCount || 0),
                subId: hasSubscription ? p.firstSubscriptionId : "",
                subName: hasSubscription ? p.firstSubscriptionName : "",
                subUrl: hasSubscription ? p.firstSubscriptionUrl : "",
                autoUpdateHours: hasSubscription ? Number(p.firstSubscriptionInterval || 0) / 60 : 0,
                lastUpdated: hasSubscription ? (String(p.firstSubscriptionLastRefresh || "") || "Never updated") : "No subscription link" }
            let cache = null
            Object.defineProperty(entry, "servers", { get: () => {
                if (cache === null) {
                    if (allServersByProfile === null)
                        allServersByProfile = coreDeck.getAllProfileServersFromUi()
                    cache = app.mapServerRows(allServersByProfile[p.id] || [])
                }
                return cache
            } })
            out[p.id] = entry
        }
        return out
    }

    property string activeInstanceId: ""
    property string lastCreatedInstanceId: ""
    onInstancesDataChanged: if (!instancesData.some(i => i.id === activeInstanceId) && instancesData.length) Qt.callLater(selectInstance, instancesData[0].id)
    Component.onCompleted: if (instancesData.length) Qt.callLater(selectInstance, instancesData[0].id)

    readonly property var emptyInstance: ({ id: "", name: "No instance", core: "—", socksPort: 0, httpPort: 0, running: false, profileId: "", activeServerId: "", totalUpGb: "0 GB", totalDownGb: "0 GB", up: 0, down: 0 })
    readonly property var emptyProfile: ({ type: "manual", name: "No profile", servers: [], subUrl: "", usedGb: 0, totalGb: 0, expireDate: "—", autoUpdateHours: 0, lastUpdated: "" })

    function getInstanceById(id) { return id === "tor-service" || torServiceData.id === id ? torServiceData : (warpServiceData.enabled && warpServiceData.id === id ? warpServiceData : (instancesData.find(i => i.id === id) || emptyInstance)) }
    function getActiveInstance() { return instancesData.find(i => i.id === activeInstanceId) || instancesData[0] || emptyInstance }
    function getProfileKeys() { return Object.keys(profilesData) }
    function getActiveProfile() { return profilesData[getActiveInstance().profileId] || profilesData[getProfileKeys()[0]] || emptyProfile }
    function getActiveServer() { return getActiveProfile().servers.find(s => s.id === getActiveInstance().activeServerId) || null }
    function getFilteredLogs() {
        logTick; revision
        const q = logSearchText.trim().toLowerCase()
        const level = logLevelFilter === "ALL" ? "" : logLevelFilter.toLowerCase()
        return String(coreDeck.getInstanceLogsFromUi(getActiveInstance().id, 500)).split("\n")
            .filter(l => l && (!level || l.toLowerCase().indexOf(level) >= 0) && (!q || l.toLowerCase().indexOf(q) >= 0))
    }
    function ms(v) { return v !== undefined && v !== null && v >= 0 ? v + " ms" : "—" }
    function flag(code) {
        const c = String(code || "").toUpperCase()
        return /^[A-Z]{2}$/.test(c) ? String.fromCodePoint(...[...c].map(ch => 0x1F1E6 + ch.charCodeAt(0) - 65)) : ""
    }
    function ipText(s) { return s ? (s.hops.length ? s.hops.length + " hops" : s.host + ":" + s.port) : "—" }

    // Which test is running right now: key "<serverId>:<mode>"
    property var busy: ({})
    function isBusy(id, mode) { return !!busy[id + ":" + mode] }
    function markBusy(id, mode, profId) {
        const d = coreDeck.serverDetailsFromUi(profId, id)
        const b = Object.assign({}, busy); b[id + ":" + mode] = { profId: profId, before: d[mode], until: Date.now() + (mode === "tcp" ? 15000 : 70000) }; busy = b
    }
    property Timer busyTimer: Timer {
        interval: 600; running: Object.keys(app.busy).length > 0; repeat: true
        onTriggered: {
            const b = Object.assign({}, app.busy); let changed = false
            for (const k in b) {
                const id = k.split(":")[0], mode = k.split(":")[1]
                const d = coreDeck.serverDetailsFromUi(b[k].profId, id)
                if (Date.now() > b[k].until || (d[mode] !== undefined && d[mode] !== b[k].before)) { delete b[k]; changed = true }
            }
            if (changed) { app.busy = b; app.revision++ }
        }
    }

    // ---- exit IP, always asked through the instance itself
    property var exitInfo: ({})
    property var pending: ({})
    property var exitGeneration: ({})
    property int nextReq: 1
    property var apiResult: ({ rows: [], title: "" })
    signal apiResultReady()
    property Connections fetchBackend: Connections {
        target: coreDeck
        function onProxyFetchFinished(id, ok, status, body) {
            const cb = app.pending[id]
            if (cb) { delete app.pending[id]; cb(ok, status, body) }
        }
    }
    function fetchVia(instId, url, headers, cb) {
        const id = nextReq++
        pending[id] = cb
        coreDeck.fetchThroughInstance(id, instId, url, JSON.stringify(headers || {}))
    }
    function normalizeGeo(j) {
        const cc = String(j.country_code || (String(j.country || "").length === 2 ? j.country : "") || "").toUpperCase()
        const name = j.country_name || (String(j.country || "").length > 2 ? j.country : "")
        return { ip: String(j.ip || ""), country: name, code: cc, city: j.city || "", region: j.region || "", timezone: j.timezone || "",
                 org: j.organization_name || j.organization || j.org || "", asn: j.asn || "", hostname: j.hostname || "" }
    }
    function merge(base, add) { const o = Object.assign({}, base); for (const k in add) if (!o[k] && add[k]) o[k] = add[k]; return o }
    function checkExit(instId) {
        // Ignore late replies from an earlier check for this same Instance.
        // Request IDs already isolate concurrent requests; this generation
        // also prevents an older batch overwriting a newer result after retry/stop.
        const generation = (exitGeneration[instId] || 0) + 1
        const generations = Object.assign({}, exitGeneration)
        generations[instId] = generation
        exitGeneration = generations

        const inst = getInstanceById(instId)
        if (!inst || !inst.running) {
            setExit(instId, { error: "Instance is not running", at: new Date() })
            return
        }
        const state = { v4: {}, v6: {}, errors: [] }
        let left = 4
        setExit(instId, Object.assign({}, exitInfo[instId], { busy: true, error: "" }))
        const urls = ["https://ipv4.geojs.io/v1/ip/geo.json", "https://ipv6.geojs.io/v1/ip/geo.json", "https://ipinfo.io/json", "https://v6.ipinfo.io/json"]
        for (const u of urls) fetchVia(instId, u, {}, (ok, status, body) => {
            if (exitGeneration[instId] !== generation) return
            if (ok) {
                try {
                    const n = normalizeGeo(JSON.parse(body))
                    if (n.ip) { const fam = n.ip.indexOf(":") >= 0 ? "v6" : "v4"; state[fam] = merge(state[fam], n) }
                    else state.errors.push(u.split("/")[2] + ": response did not contain an IP address")
                } catch (e) { state.errors.push(u.split("/")[2] + ": invalid JSON response") }
            } else {
                const detail = String(body || (status ? "HTTP " + status : "connection failed")).replace(/\s+/g, " ").slice(0, 140)
                state.errors.push(u.split("/")[2] + ": " + detail)
            }
            if (--left === 0) {
                const best = merge(state.v6.ip ? state.v6 : state.v4, state.v4.ip ? state.v4 : state.v6)
                setExit(instId, { v4: state.v4.ip || "", v6: state.v6.ip || "", country: best.country, code: best.code, city: best.city, region: best.region,
                    timezone: best.timezone, org: best.org, at: new Date(),
                    error: (state.v4.ip || state.v6.ip) ? "" : "Could not reach the IP services through this instance (" + state.errors.join("; ") + ")" })
            }
        })
    }
    function setExit(id, v) { const n = Object.assign({}, exitInfo); n[id] = v; exitInfo = n }
    function flatten(o, prefix, out) {
        for (const k in o) {
            const v = o[k], key = prefix ? prefix + "." + k : k
            if (v && typeof v === "object" && !Array.isArray(v)) flatten(v, key, out)
            else out.push([key, Array.isArray(v) ? v.map(x => typeof x === "object" ? JSON.stringify(x) : x).join(", ") : String(v)])
        }
        return out
    }
    function checkWithApi(instId) {
        const url = fileReader.value("apiUrl", ""), key = fileReader.value("apiKey", ""), header = fileReader.value("apiHeader", "")
        if (!url) { infoRequested("IP API", "Set the API URL in Settings first."); return }
        const headers = {}
        if (header && key) headers[header] = key
        fetchVia(instId, url.replace("{key}", encodeURIComponent(key)), headers, (ok, status, body) => {
            let rows = []
            if (ok) { try { rows = flatten(JSON.parse(body), "", []) } catch (e) { rows = [["response", body.slice(0, 2000)]] } }
            else rows = [["error", status ? "HTTP " + status + " — " + body : body]]
            apiResult = { rows: rows, title: getInstanceById(instId).name + " — " + url.split("?")[0] }
            apiResultReady()
        })
    }
    property Timer exitTimer: Timer {
        interval: 20000; running: true; repeat: true
        onTriggered: {
            const every = Math.max(1, Number(fileReader.value("ipCheckMinutes", "5")) || 5) * 60000
            for (const i of app.instancesData.concat(app.torServiceData.id ? [app.torServiceData] : []).concat(app.warpServiceData.enabled ? [app.warpServiceData] : [])) {
                const info = app.exitInfo[i.id]
                if (i.running && (i.core !== "tor" || i.torBootstrapped) && !(info && info.busy) && (!info || !info.at || Date.now() - info.at.getTime() >= every)) app.checkExit(i.id)
            }
        }
    }

    function pingColor(ping) { return ping < 0 ? Theme.textDim : ping < 150 ? Theme.success : ping < 400 ? Theme.warning : Theme.danger }

    // Instances
    function selectInstance(id) { activeInstanceId = id; coreDeck.selectInstanceFromUi(id) }
    function createTorService() {
        const id = coreDeck.createTorServiceFromUi()
        if (id) { revision++; activeView = "tor" }
        return id
    }
    function startTorService() { coreDeck.startTorServiceFromUi() }
    function stopTorService() { coreDeck.stopTorServiceFromUi() }
    function toggleInstance(id) {
        const instance = getInstanceById(id)
        if (String(instance.core).toLowerCase() === "tor") {
            if (!instance.enabled) {
                const createdId = coreDeck.createTorServiceFromUi()
                if (createdId) { revision++; Qt.callLater(startTorService) }
            } else if (instance.running) stopTorService()
            else startTorService()
            return
        }
        if (String(instance.core).toLowerCase() === "warp") {
            if (instance.running) coreDeck.stopWarpServiceFromUi()
            else coreDeck.startWarpServiceFromUi()
            return
        }
        if (instance.running) coreDeck.stopInstanceFromUi(id)
        else coreDeck.startInstanceFromUi(id)
    }
    function restartInstance(id) {
        const instance = getInstanceById(id)
        if (String(instance.core).toLowerCase() === "tor") {
            if (instance.running) { stopTorService(); Qt.callLater(startTorService) }
            else if (instance.enabled) startTorService()
            return
        }
        if (String(instance.core).toLowerCase() === "warp") {
            if (instance.running) { coreDeck.stopWarpServiceFromUi(); Qt.callLater(() => coreDeck.startWarpServiceFromUi()) }
            else if (instance.enabled) coreDeck.startWarpServiceFromUi()
            return
        }
        coreDeck.restartInstanceFromUi(id)
    }
    function toggleAllInstances(run) {
        if (run) coreDeck.startAllInstancesFromUi()
        else coreDeck.stopAllInstancesFromUi()
        if (torServiceData.enabled) {
            if (run && !torServiceData.running) startTorService()
            else if (!run && torServiceData.running) stopTorService()
        }
        if (warpServiceData.enabled) {
            if (run && !warpServiceData.running) coreDeck.startWarpServiceFromUi()
            else if (!run && warpServiceData.running) coreDeck.stopWarpServiceFromUi()
        }
    }
    function deleteInstance(id) {
        const instance = getInstanceById(id)
        if (String(instance.core).toLowerCase() === "tor" || String(instance.core).toLowerCase() === "warp") return
        confirmRequested("Delete Instance", "Delete " + instance.name + "?", () => coreDeck.removeInstanceFromUi(id))
    }
    function createInstance(name, core, port, profileId, serverId) {
        lastCreatedInstanceId = ""
        // Keep backend invocation isolated: a QML exception must never hide a
        // successful database insert or leave the dialog silently open.
        const coreNames = {
            "Xray": "xray",
            "sing-box": "singbox",
            "Concord": "concord"
        }
        const coreType = coreNames[String(core)] || ""
        if (!coreType) {
            infoRequested("Instance creation failed", "Select a supported Core: Xray, sing-box, or Concord.")
            return false
        }
        const requestedPort = Number(port) > 0 ? Number(port) : 0
        let id = ""
        try {
            id = coreDeck.createInstanceWithSettingsFromUi(name, coreType, requestedPort,
                requestedPort > 0 ? requestedPort + 1 : 0, profileId || "", serverId || "",
                1, false) // LogLevel::Info; LogLevel is a C++ enum, not a QML-registered enum.
        } catch (error) {
            console.error("[InstanceCreate] QML-to-C++ invocation failed:", error)
            infoRequested("Instance creation failed", String(error))
            return false
        }
        if (!id || String(id).length === 0) return false
        lastCreatedInstanceId = String(id)

        revision++
        try {
            selectInstance(String(id))
        } catch (selectionError) {
            // The database insert has already succeeded. A post-create
            // selection/UI refresh failure must never report that creation
            // failed or leave the Create dialog open as if nothing happened.
            console.error("[InstanceCreate] Instance created, but selection failed:", selectionError)
            infoRequested("Instance created", "The Instance was saved, but CoreDeck could not select it automatically. Select it from the Instance list.")
        }

        // C++ applies Profile defaults. Fill only sections not defined by the
        // Profile with application defaults; this is post-create best effort.
        try {
            const profile = profileId ? App.profilesData[profileId] : null
            let profileHasDns = false
            let profileHasRouting = false
            if (profile) {
                try {
                    const parsed = JSON.parse(profile.dnsJson || "")
                    profileHasDns = !!parsed && typeof parsed === "object" && !Array.isArray(parsed)
                } catch (e) {}
                try {
                    const parsed = JSON.parse(profile.routingRulesJson || "")
                    profileHasRouting = Array.isArray(parsed) || (!!parsed && typeof parsed === "object")
                } catch (e) {}
            }
            if (!profileHasDns || !profileHasRouting) {
                const details = coreDeck.getInstanceDetailsFromUi(String(id))
                let dns = {}
                let rules = []
                try { dns = JSON.parse(details.dns || "{}") } catch (e) {}
                try { rules = JSON.parse(details.routingRules || "[]") } catch (e) {}
                if (!profileHasDns)
                    dns = { servers: fileReader.value("defaultDns", "1.1.1.1, 8.8.8.8").split(",").map(s => s.trim()).filter(s => s) }
                if (!profileHasRouting)
                    rules = routingRules([["lan", "lanDirect", "1"], ["iran", "irDirect", "0"]]
                        .filter(x => fileReader.value(x[1], x[2]) === "1").map(x => x[0]))
                if (!coreDeck.saveRoutingFromUi(String(id), JSON.stringify(rules), JSON.stringify(dns)))
                    console.warn("[InstanceCreate] Instance created, but application defaults could not be applied.")
            }
        } catch (error) {
            console.error("[InstanceCreate] post-create defaults failed:", error)
            infoRequested("Instance created with a warning", "The Instance was created, but application-wide DNS/routing defaults could not be applied: " + String(error))
        }
        return true
    }
    function setInstanceWarp(id, enabled) {
        try {
            if (!coreDeck.setInstanceWarpEnabledFromUi(String(id), enabled)) { revision++; return false }
        } catch (error) {
            console.error("[InstanceWarp] invocation failed:", error)
            infoRequested("Cloudflare WARP", String(error))
            return false
        }
        revision++
        return true
    }
    function updateInstanceSettings(id, core, socks, http, autoStart) {
        const i = getInstanceById(id)
        coreDeck.saveInstanceSettingsAndServerFromUi(id, i.name, i.profileId,
            core === "Xray" ? "xray" : "singbox", socks, http, i.logLevel, autoStart, i.serverId, i.running)
    }
    function changeInstanceProfile(profileId) { coreDeck.selectProfileForInstanceFromUi(getActiveInstance().id, profileId) }

    // Servers. A Chain is just a server of its profile.
    signal chainEditRequested(string profId, string serverId)
    function selectServer(profId, serverId) {
        const inst = getActiveInstance()
        if (inst.profileId && inst.profileId !== profId) {
            infoRequested("CoreDeck", "The active instance uses another profile. Switch its profile first.")
            return
        }
        coreDeck.selectServerForInstanceFromUi(inst.id, serverId)
    }
    function activeProfileKey() { return getActiveInstance().profileId || getProfileKeys()[0] || "" }
    function testServer(profId, id, mode) {
        markBusy(id, mode, profId)
        const entry = profilesData[profId].servers.find(s => s.id === id)
        if (mode === "tcp" && !(entry && (entry.hops.length || ["hysteria2", "tuic", "wireguard"].indexOf(entry.proto.toLowerCase()) >= 0))) coreDeck.testServerLatency(profId, id)
        else if (mode === "tcp") coreDeck.testServerTunnelFromUi(profId, id)
        else if (mode === "real") coreDeck.testServerTunnelFromUi(profId, id)
        else coreDeck.testServerSpeedFromUi(profId, id)
    }
    function testAllLatency() { coreDeck.testAllServerLatenciesFromUi(activeProfileKey()) }
    function deleteServer(profId, id) {
        const impact = coreDeck.serverDeletionImpactFromUi(profId, id)
        if (!impact.allowed) {
            infoRequested("Delete Server", impact.message || "This server cannot be deleted yet.")
            return
        }
        confirmRequested("Delete Server", "Delete " + (impact.serverName || "this server") + "?", () => coreDeck.removeServerFromUi(profId, id))
    }
    function saveChain(profId, name, hopIds, editingId) { return coreDeck.saveChainFromUi(profId, name, hopIds, editingId) }

    // Profiles
    function createProfile(name) {
        const id = coreDeck.createProfileFromUi(name)
        if (id) revision++
        return id
    }
    function createNewProfile(name, url) {
        const id = coreDeck.createProfileWithSubscriptionFromUi(name, url, 720)
        if (!id) return ""
        revision++
        selectedProfileManageId = id
        openProfileId = id
        return id
    }
    function manualTarget(id) { return coreDeck.manualProfileTargetFromUi(id || "") }
    function importText(text, profId, sourceName) {
        const source = String(text || "").trim()
        if (!source) { infoRequested("Import", "Nothing to import."); return }
        const id = manualTarget(profId)
        selectedProfileManageId = id
        const normalizedSource = source.toLowerCase()
        if (normalizedSource.includes("[interface]") && normalizedSource.includes("[peer]")) {
            wireGuardImportRequested(id, source, String(sourceName || "Imported WireGuard"))
            return
        }

        // The existing Profile > From File action accepts both share-link lists
        // and native Xray JSON. Preserve the full outbound objects through the
        // importer instead of treating JSON as plain text/share links.
        let parsed = null
        if (source.startsWith("{")) {
            try { parsed = JSON.parse(source) } catch (error) { parsed = null }
        }
        if (parsed && Array.isArray(parsed.outbounds)) {
            coreDeck.importXrayConfig(id, source)
        } else {
            coreDeck.importServers(id, source)
        }
        revision++
    }
    function addServer(profId, proto, name, host, port, settings) {
        const id = manualTarget(profId)
        selectedProfileManageId = id
        const before = loadServers(id).map(s => s.id)
        coreDeck.addServerFromUi(id, proto, name, host, port, settings)
        if (favoriteNext) for (const s of loadServers(id)) if (before.indexOf(s.id) < 0) coreDeck.setFavoriteFromUi(id, s.id, true)
        favoriteNext = false
        revision++
    }
    function importFromClipboard() { clipboardRequested("") }
    function deleteProfile(id) { coreDeck.removeProfile(id); openProfileId = ""; revision++ }
    function updateSubscription(id) {
        const p = profilesData[id]
        if (p && p.subId) coreDeck.refreshSubscriptionFromUi(id, p.subId)
        else infoRequested("Subscription", "This profile has no subscription link.")
    }
    function saveSubscription(id, url, minutes) {
        const p = profilesData[id]
        coreDeck.updateSubscriptionFromUi(id, p.subId, p.subName, url, minutes)
    }

    readonly property var routingPresets: ({
        lan: { type: "field", ip: ["10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "127.0.0.0/8", "fc00::/7"], outboundTag: "direct" },
        iran: { type: "field", domain: ["domain:ir"], outboundTag: "direct" },
        ads: { type: "field", domain: ["geosite:category-ads-all"], outboundTag: "block" }
    })
    readonly property var v2rayDns: ({"hosts": {"dns.google": ["8.8.8.8", "8.8.4.4", "2001:4860:4860::8888", "2001:4860:4860::8844"], "dns.alidns.com": ["223.5.5.5", "223.6.6.6", "2400:3200::1", "2400:3200:baba::1"], "one.one.one.one": ["1.1.1.1", "1.0.0.1", "2606:4700:4700::1111", "2606:4700:4700::1001"], "1dot1dot1dot1.cloudflare-dns.com": ["1.1.1.1", "1.0.0.1", "2606:4700:4700::1111", "2606:4700:4700::1001"], "cloudflare-dns.com": ["104.16.249.249", "104.16.248.249", "2606:4700::6810:f8f9", "2606:4700::6810:f9f9"], "dns.cloudflare.com": ["162.159.61.8", "172.64.41.8", "2a06:98c1:52::8", "2803:f800:53::8"], "dot.pub": ["1.12.12.12", "120.53.53.53"], "doh.pub": ["1.12.12.12", "120.53.53.53"], "dns.quad9.net": ["9.9.9.9", "149.112.112.112", "2620:fe::fe", "2620:fe::9"], "dns.yandex.net": ["77.88.8.8", "77.88.8.1", "2a02:6b8::feed:0ff", "2a02:6b8:0:1::feed:0ff"], "dns.sb": ["45.11.45.11", "185.222.222.222", "2a09::", "2a11::"], "dns.umbrella.com": ["208.67.220.220", "208.67.222.222", "2620:119:35::35", "2620:119:53::53"], "dns.sse.cisco.com": ["208.67.220.220", "208.67.222.222", "2620:119:35::35", "2620:119:53::53"], "engage.cloudflareclient.com": ["162.159.192.1", "2606:4700:d0::a29f:c001"]}, "servers": [{"address": "223.5.5.5", "domains": ["full:dns.alidns.com", "full:cloudflare-dns.com"], "skipFallback": true}, {"address": "https://dns.alidns.com/dns-query", "domains": ["domain:alidns.com", "domain:doh.pub", "domain:dot.pub", "domain:360.cn", "domain:onedns.net"], "skipFallback": true, "tag": "direct-dns-1"}, {"address": "https://cloudflare-dns.com/dns-query", "domains": ["geosite:google"], "skipFallback": true}, {"address": "https://dns.alidns.com/dns-query", "domains": ["geosite:private", "geosite:cn"], "skipFallback": true, "tag": "direct-dns-2"}, "https://cloudflare-dns.com/dns-query"], "tag": "dns-module"})
    readonly property var v2rayRules: ([{"type": "field", "port": "443", "network": "udp", "outboundTag": "block"}, {"type": "field", "outboundTag": "proxy", "domain": ["geosite:google"]}, {"type": "field", "outboundTag": "direct", "ip": ["geoip:private"]}, {"type": "field", "outboundTag": "direct", "domain": ["geosite:private"]}, {"type": "field", "outboundTag": "direct", "ip": ["223.5.5.5", "223.6.6.6", "2400:3200::1", "2400:3200:baba::1", "119.29.29.29", "1.12.12.12", "120.53.53.53", "2402:4e00::", "2402:4e00:1::", "180.76.76.76", "2400:da00::6666", "114.114.114.114", "114.114.115.115", "114.114.114.119", "114.114.115.119", "114.114.114.110", "114.114.115.110", "180.184.1.1", "180.184.2.2", "101.226.4.6", "218.30.118.6", "123.125.81.6", "140.207.198.6", "1.2.4.8", "210.2.4.8", "52.80.66.66", "117.50.22.22", "2400:7fc0:849e:200::4", "2404:c2c0:85d8:901::4", "117.50.10.10", "52.80.52.52", "2400:7fc0:849e:200::8", "2404:c2c0:85d8:901::8", "117.50.60.30", "52.80.60.30"]}, {"type": "field", "outboundTag": "direct", "domain": ["domain:alidns.com", "domain:doh.pub", "domain:dot.pub", "domain:360.cn", "domain:onedns.net"]}, {"type": "field", "outboundTag": "direct", "ip": ["geoip:cn"]}, {"type": "field", "outboundTag": "direct", "domain": ["geosite:cn"]}, {"type": "field", "inboundTag": ["direct-dns-1", "direct-dns-2"], "outboundTag": "direct"}, {"type": "field", "inboundTag": ["dns-module"], "outboundTag": "proxy"}])
    function routingRules(names) { return names.map(n => routingPresets[n]) }
    function serverSummary(s) {
        if (!s) return "No server selected"
        return s.name + "  •  " + s.proto + "  •  " + (s.hops.length ? s.net : s.addr) + "  •  " + (s.ping >= 0 ? s.ping + " ms" : s.status)
    }

    function configJson() { return JSON.stringify({ profiles: profilesData }, null, 2) }
    function clearLogs() { coreDeck.clearLogsFromUi(getActiveInstance().id, "core"); logTick++ }
    function exportLogsToConsole() { infoRequested("Logs", getFilteredLogs().join("\n")) }
    function appendLog(id, message) { infoRequested("CoreDeck", message) }

    // Live throughput from the backend counters
    property string liveTrafficText: "↑ 0 KB/s  ↓ 0 KB/s"
    property color liveTrafficColor: Theme.textDim
    property real liveUpMbps: 0
    property real liveDownMbps: 0
    property var trafficHistory: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    property var last: null
    property var speeds: ({})
    property var upHistory: []
    property var downHistory: []
    property Timer trafficTimer: Timer {
        interval: 1000; running: true; repeat: true
        onTriggered: {
            const next = {}
            let up = 0, down = 0
            for (const inst of app.instancesData.concat([app.dashboardTorData]).concat(app.warpServiceData.enabled ? [app.dashboardWarpData] : [])) {
                const old = app.speeds[inst.id]
                const u = old ? Math.max(0, inst.up - old.upTotal) / 1048576 : 0
                const d = old ? Math.max(0, inst.down - old.downTotal) / 1048576 : 0
                next[inst.id] = { up: u, down: d, upTotal: inst.up, downTotal: inst.down }
                up += u; down += d
            }
            app.speeds = next
            app.upHistory = app.upHistory.concat([up]).slice(-60)
            app.downHistory = app.downHistory.concat([down]).slice(-60)
            if (app.instancesData.some(x => x.running) || app.torServiceData.running || app.warpServiceData.running) { app.statsTick++; app.logTick++ }
            if (app.progress) app.progress = coreDeck.testProgressFromUi()
            const i = app.getActiveInstance()
            const same = app.last && app.last.id === i.id
            app.liveUpMbps = same ? Math.max(0, i.up - app.last.up) / 1048576 : 0
            app.liveDownMbps = same ? Math.max(0, i.down - app.last.down) / 1048576 : 0
            app.last = { id: i.id, up: i.up, down: i.down }
            app.liveTrafficText = "↑ " + app.liveUpMbps.toFixed(2) + " MB/s  ↓ " + app.liveDownMbps.toFixed(2) + " MB/s"
            app.liveTrafficColor = i.running ? Theme.success : Theme.textDim
            app.trafficHistory = app.trafficHistory.slice(1).concat([Math.min(100, app.liveDownMbps * 10)])
        }
    }
}
