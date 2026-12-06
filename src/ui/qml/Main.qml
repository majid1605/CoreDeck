import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    title: "CoreDeck — Multi-Instance Proxy Manager"
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    minimumWidth: 1100
    minimumHeight: 700
    width: 1440
    height: 900
    readonly property var customThemeTokens: coreDeck.appSettings.customTokens || ({})
    property string pendingTheme: coreDeck.currentTheme
    property string pendingAccent: coreDeck.currentAccent
    readonly property var pendingPalette: {
        var theme = pendingTheme
        var light = theme === "paper-light" || theme === "sand-light" || theme === "light" || (theme === "system" && coreDeck.systemPrefersLight)
        var p
        if (theme === "midnight-navy") {
            p = { light:false, background:"#0F1A2B", panel:"#13203A", surface:"#18263F", secondarySurface:"#1E2D49", border:"#2A3A57", borderStrong:"#3A4B69", text:"#E8EEF8", secondaryText:"#C0CBDD", muted:"#94A3BB", sunken:"#0F1A2B", success:"#3FCF8E", successSoft:"#143A33", warning:"#F5A524", warningSoft:"#3A2D1C", danger:"#F26D6D", dangerSoft:"#3A2028", amber:"#F5A524" }
        } else if (theme === "oled-black") {
            p = { light:false, background:"#000000", panel:"#050505", surface:"#0D0D0F", secondarySurface:"#141418", border:"#1F1F24", borderStrong:"#2D2D34", text:"#F2F2F2", secondaryText:"#B8B8C0", muted:"#8E8E96", sunken:"#000000", success:"#3FCF8E", successSoft:"#102B23", warning:"#F5A524", warningSoft:"#2C2113", danger:"#F26D6D", dangerSoft:"#2B151A", amber:"#F5A524" }
        } else if (theme === "sand-light") {
            p = { light:true, background:"#F5F1EA", panel:"#FFFDF9", surface:"#FFFDF9", secondarySurface:"#F1ECE3", border:"#E6DED2", borderStrong:"#D8CFC0", text:"#29251F", secondaryText:"#554F46", muted:"#777064", sunken:"#F8F4ED", success:"#1C8054", successSoft:"#E8F4EB", warning:"#986000", warningSoft:"#F7EEDC", danger:"#B83C38", dangerSoft:"#F9E8E5", amber:"#F5A524" }
        } else if (light) {
            p = { light:true, background:"#F4F6F9", panel:"#FFFFFF", surface:"#FFFFFF", secondarySurface:"#F0F2F5", border:"#E1E5EB", borderStrong:"#CDD3DB", text:"#12161D", secondaryText:"#3B4350", muted:"#5E6875", sunken:"#F7F8FA", success:"#0F7F50", successSoft:"#E6F6EE", warning:"#A15C00", warningSoft:"#FFF3DF", danger:"#C9302C", dangerSoft:"#FDECEC", amber:"#F5A524" }
        } else {
            p = { light:false, background:"#0B0E13", panel:"#0E1218", surface:"#12161D", secondarySurface:"#171C24", border:"#222934", borderStrong:"#2A313C", text:"#E6EAF0", secondaryText:"#B4BCC8", muted:"#8B95A3", sunken:"#0B0E13", success:"#3FCF8E", successSoft:"#153426", warning:"#F5A524", warningSoft:"#332817", danger:"#F26D6D", dangerSoft:"#3A2020", amber:"#F5A524" }
        }
        if (pendingTheme === coreDeck.currentTheme) {
            p.background = customThemeTokens.background || p.background
            p.panel = customThemeTokens.panel || p.panel
            p.surface = customThemeTokens.surface || p.surface
            p.secondarySurface = customThemeTokens.secondarySurface || p.secondarySurface
            p.border = customThemeTokens.border || p.border
            p.borderStrong = customThemeTokens.borderStrong || p.borderStrong
            p.text = customThemeTokens.text || p.text
            p.secondaryText = customThemeTokens.secondaryText || p.secondaryText
            p.muted = customThemeTokens.muted || p.muted
            p.sunken = customThemeTokens.sunken || p.sunken
            p.success = customThemeTokens.success || p.success
            p.successSoft = customThemeTokens.successSoft || p.successSoft
            p.warning = customThemeTokens.warning || p.warning
            p.warningSoft = customThemeTokens.warningSoft || p.warningSoft
            p.danger = customThemeTokens.danger || p.danger
            p.dangerSoft = customThemeTokens.dangerSoft || p.dangerSoft
            p.amber = customThemeTokens.amber || p.amber
        }
        return p
    }
    function previewAccentFor(name) {
        var light = pendingPalette.light
        if (name === "teal") return light ? "#0E8577" : "#22B8A6"
        if (name === "violet") return light ? "#6A4BD8" : "#9B7BFF"
        if (name === "amber") return light ? "#A15C00" : "#F5A524"
        if (name === "rose") return light ? "#C23A61" : "#F06A8D"
        return light ? "#2F6BEF" : "#5B8CFF"
    }
    function previewAccentText() {
        if (pendingTheme === coreDeck.currentTheme && pendingAccent === coreDeck.currentAccent && customThemeTokens.accentText)
            return customThemeTokens.accentText
        var light = pendingPalette.light
        if (pendingAccent === "teal") return light ? "#0E8577" : "#72D9CD"
        if (pendingAccent === "violet") return light ? "#6A4BD8" : "#B9A5FF"
        if (pendingAccent === "amber") return light ? "#A15C00" : "#FFC15C"
        if (pendingAccent === "rose") return light ? "#C23A61" : "#FFA0B6"
        return light ? "#2556CC" : "#8FB0FF"
    }
    function previewAccentSoft() {
        if (pendingTheme === coreDeck.currentTheme && pendingAccent === coreDeck.currentAccent && customThemeTokens.accentSoft)
            return customThemeTokens.accentSoft
        if (pendingAccent === "teal") return pendingPalette.light ? "#E3F6F3" : (pendingTheme === "midnight-navy" ? "#153B3A" : "#12332F")
        if (pendingAccent === "violet") return pendingPalette.light ? "#F0EBFF" : (pendingTheme === "midnight-navy" ? "#30264D" : "#29213F")
        if (pendingAccent === "amber") return pendingPalette.light ? "#FFF3DF" : (pendingTheme === "midnight-navy" ? "#3B301E" : "#332817")
        if (pendingAccent === "rose") return pendingPalette.light ? "#FDEBF0" : (pendingTheme === "midnight-navy" ? "#3C2535" : "#3A202B")
        return pendingPalette.light ? "#EAF0FF" : (pendingTheme === "midnight-navy" ? "#203253" : "#1B2740")
    }
    function previewOnAccent() {
        if (pendingTheme === coreDeck.currentTheme && pendingAccent === coreDeck.currentAccent && customThemeTokens.onAccent)
            return customThemeTokens.onAccent
        return pendingPalette.light ? "#FFFFFF" : (pendingTheme === "oled-black" ? "#000000" : (pendingTheme === "midnight-navy" ? "#0F1A2B" : "#0B0E13"))
    }
    function previewAccentRing() {
        if (pendingTheme === coreDeck.currentTheme && pendingAccent === coreDeck.currentAccent && customThemeTokens.accentRing)
            return customThemeTokens.accentRing
        if (pendingAccent === "teal") return pendingPalette.light ? "#590E8577" : "#5922B8A6"
        if (pendingAccent === "violet") return pendingPalette.light ? "#596A4BD8" : "#599B7BFF"
        if (pendingAccent === "amber") return pendingPalette.light ? "#59A15C00" : "#59F5A524"
        if (pendingAccent === "rose") return pendingPalette.light ? "#59C23A61" : "#59F06A8D"
        return pendingPalette.light ? "#592F6BEF" : "#595B8CFF"
    }
    readonly property bool navyTheme: coreDeck.currentTheme === "midnight-navy"
    readonly property bool oledTheme: coreDeck.currentTheme === "oled-black"
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    function presetAccent() {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#0E8577" : "#22B8A6"
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#6A4BD8" : "#9B7BFF"
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#A15C00" : "#F5A524"
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#C23A61" : "#F06A8D"
        return lightTheme ? "#2F6BEF" : "#5B8CFF"
    }
    function presetAccentText() {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#0E8577" : "#72D9CD"
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#6A4BD8" : "#B9A5FF"
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#A15C00" : "#FFC15C"
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#C23A61" : "#FFA0B6"
        return lightTheme ? "#2556CC" : "#8FB0FF"
    }
    function presetAccentSoft() {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#E3F6F3" : (navyTheme ? "#153B3A" : "#12332F")
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#F0EBFF" : (navyTheme ? "#30264D" : "#29213F")
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#FFF3DF" : (navyTheme ? "#3B301E" : "#332817")
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#FDEBF0" : (navyTheme ? "#3C2535" : "#3A202B")
        return lightTheme ? "#EAF0FF" : (navyTheme ? "#203253" : "#1B2740")
    }
    function presetAccentRing() {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#590E8577" : "#5922B8A6"
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#596A4BD8" : "#599B7BFF"
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#59A15C00" : "#59F5A524"
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#59C23A61" : "#59F06A8D"
        return lightTheme ? "#592F6BEF" : "#595B8CFF"
    }
    property color page: customThemeTokens.background || (navyTheme ? "#0F1A2B" : (oledTheme ? "#000000" : (lightTheme ? "#F4F6F9" : "#0B0E13")))
    property color panel: customThemeTokens.panel || (navyTheme ? "#13203A" : (oledTheme ? "#050505" : (lightTheme ? "#FFFFFF" : "#0E1218")))
    property color card: customThemeTokens.surface || (navyTheme ? "#18263F" : (oledTheme ? "#0D0D0F" : (lightTheme ? "#FFFFFF" : "#12161D")))
    property color line: customThemeTokens.border || (navyTheme ? "#2A3A57" : (oledTheme ? "#1F1F24" : (lightTheme ? "#E1E5EB" : "#222934")))
    property color textPrimary: customThemeTokens.text || (navyTheme ? "#E8EEF8" : (oledTheme ? "#F2F2F2" : (lightTheme ? "#12161D" : "#E6EAF0")))
    property color textMuted: customThemeTokens.muted || (navyTheme ? "#94A3BB" : (oledTheme ? "#8E8E96" : (lightTheme ? "#5E6875" : "#8B95A3")))
    property color accent: presetAccent()
    property color surface2: customThemeTokens.secondarySurface || (navyTheme ? "#1E2D49" : (oledTheme ? "#141418" : (lightTheme ? "#F0F2F5" : "#171C24")))
    property color sunken: customThemeTokens.sunken || (navyTheme ? "#0F1A2B" : (oledTheme ? "#000000" : (lightTheme ? "#F7F8FA" : "#0B0E13")))
    property color borderStrong: customThemeTokens.borderStrong || (navyTheme ? "#3A4B69" : (oledTheme ? "#2D2D34" : (lightTheme ? "#CDD3DB" : "#2A313C")))
    property color textSecondary: customThemeTokens.secondaryText || (navyTheme ? "#C0CBDD" : (oledTheme ? "#B8B8C0" : (lightTheme ? "#3B4350" : "#B4BCC8")))
    property color accentText: customThemeTokens.accentText || presetAccentText()
    property color onAccent: customThemeTokens.onAccent || (lightTheme ? "#FFFFFF" : (oledTheme ? "#000000" : (navyTheme ? "#0F1A2B" : "#0B0E13")))
    property color success: customThemeTokens.success || (lightTheme ? "#0F7F50" : "#3FCF8E")
    property color warn: customThemeTokens.warning || (lightTheme ? "#A15C00" : "#F5A524")
    property color danger: customThemeTokens.danger || (lightTheme ? "#C9302C" : "#F26D6D")
    property color successSoft: customThemeTokens.successSoft || (navyTheme ? "#143A33" : (oledTheme ? "#102B23" : (lightTheme ? "#E6F6EE" : "#153426")))
    property color warningSoft: customThemeTokens.warningSoft || (navyTheme ? "#3A2D1C" : (oledTheme ? "#2C2113" : (lightTheme ? "#FFF3DF" : "#332817")))
    property color dangerSoft: customThemeTokens.dangerSoft || (navyTheme ? "#3A2028" : (oledTheme ? "#2B151A" : (lightTheme ? "#FDECEC" : "#3A2020")))
    property color amber: customThemeTokens.amber || "#F5A524"
    property color accentSoft: customThemeTokens.accentSoft || presetAccentSoft()
    property color accentRing: customThemeTokens.accentRing || presetAccentRing()
    property string pageName: "Dashboard"
    property bool profileServersVisible: true
    property string profileTab: "Manual"
    property string profileSearchText: ""
    property string profileServerSortMode: "Manual order"
    property bool instancesExpanded: true
    property bool profilesExpanded: true
    readonly property bool compactSidebar: width / uiScaleFactor < 1100
    property var bandwidthHistory: []
    property var liveConnections: []
    property double lastTrafficSampleAt: 0
    property string trafficSelectedInstanceId: ""
    property string trafficRange: "15m"
    property string configEditorText: ""
    property string configEditorSelectedInstance: ""
    property string configEditorSelectedMode: "generated"
    property string coreManagerStatus: coreDeck.coreManagerStatus
    property string corePathTarget: "xray"
    property string settingsSection: "General"
    property string editingProfileId: ""
    property string pendingDeleteProfileId: ""
    property string pendingDeleteInstanceId: ""
    property string dnsEditingInstanceId: ""
    property string dnsRoutingStatus: coreDeck.dnsRoutingStatus
    property string proxyChainStatus: coreDeck.proxyChainStatus
    property string editingSubscriptionId: ""
    property string logsSelectedInstanceId: ""
    property string logsActiveTab: "Core output"
    property string logsFilterText: ""
    property bool logsPaused: false
    property bool logsFollowTail: true
    property bool logsTraceEnabled: true
    property bool logsDebugEnabled: true
    property bool logsInfoEnabled: true
    property bool logsWarnEnabled: true
    property bool logsErrorEnabled: true
    property string logsRawText: ""
    property string logsDisplayText: ""
    property string logsStatus: ""
    property string pendingDeleteSubscriptionId: ""
    property string pendingDeleteServerId: ""
    property string exportingChainProfileId: ""
    property string exportingChainId: ""
    property string exportingProfileId: ""
    property string themeStatus: ""
    readonly property real uiScaleFactor: Math.max(0.8, Math.min(1.4, Number(coreDeck.appSettings.uiScale || 100) / 100))
    readonly property int cardPadding: coreDeck.appSettings.density === "compact" ? 10 : (coreDeck.appSettings.density === "spacious" ? 16 : 14)
    readonly property int cardRadius: Math.max(0, Math.min(20, Number(coreDeck.appSettings.cornerRadius === undefined ? 12 : coreDeck.appSettings.cornerRadius)))
    readonly property string codeFontFamily: coreDeck.appSettings.codeFont || "JetBrains Mono"
    function trafficSelectedInstances() {
        return trafficSelectedInstanceId.length
            ? coreDeck.instances.filter(function(instance) { return instance.id === trafficSelectedInstanceId })
            : coreDeck.instances
    }
    function trafficCurrentRate(key) {
        if (!trafficSelectedInstanceId.length) return Number(coreDeck.dashboardTraffic[key] || 0)
        var selected = trafficSelectedInstances()
        return selected.length ? Number(selected[0][key] || 0) : 0
    }
    function trafficTotalBytes() {
        var items = trafficSelectedInstances()
        var total = 0
        for (var i = 0; i < items.length; ++i)
            total += Number(items[i].uploadedBytes || 0) + Number(items[i].downloadedBytes || 0)
        return total
    }
    function trafficActiveCount() {
        var items = trafficSelectedInstances()
        var count = 0
        for (var i = 0; i < items.length; ++i) if (items[i].running) ++count
        return count
    }
    function trafficRangeLimit() {
        if (trafficRange === "1m") return 12
        if (trafficRange === "1h") return 720
        if (trafficRange === "24h") return 17280
        return 180
    }
    function trafficSampleRate(sample, key) {
        if (!trafficSelectedInstanceId.length) return Number(sample[key] || 0)
        var perInstance = sample.byInstance ? sample.byInstance[trafficSelectedInstanceId] : null
        return perInstance ? Number(perInstance[key] || 0) : 0
    }

    function refreshLiveConnections() {
        var rows = []
        var instances = trafficSelectedInstances()
        for (var i = 0; i < instances.length; ++i) {
            var instance = instances[i]
            var raw = coreDeck.instanceAccessLogsFromUi(instance.id)
            var lines = String(raw || "").split(/\r?\n/)
            for (var j = Math.max(0, lines.length - 100); j < lines.length; ++j) {
                var line = lines[j]
                var hostMatch = line.match(/\baccepted\s+(?:tcp|udp):([^\s\[]+)/i)
                if (!hostMatch) hostMatch = line.match(/\b(?:to|destination)\s+([^\s\[]+)/i)
                if (!hostMatch) continue
                var routeMatch = line.match(/outbound\/[^\[]*\[([^\]]+)\]/i)
                if (!routeMatch) routeMatch = line.match(/\[([^\]]+)\]/)
                var ruleMatch = line.match(/\b(?:rule|matched)\s*[:=]\s*([^\s,]+)/i)
                var timeMatch = line.match(/^(\d{4}[/-]\d{2}[/-]\d{2}[ T]\d{2}:\d{2}:\d{2})/)
                rows.push({
                    host: hostMatch[1],
                    instance: instance.name,
                    route: routeMatch ? routeMatch[1] : "—",
                    rule: ruleMatch ? ruleMatch[1] : "—",
                    download: "—",
                    upload: "—",
                    time: timeMatch ? timeMatch[1] : ""
                })
            }
        }
        window.liveConnections = rows.slice(-100).reverse()
    }
    function trafficOutboundTags() {
        var counts = ({})
        for (var i = 0; i < liveConnections.length; ++i) {
            var tag = String(liveConnections[i].route || "").trim()
            if (!tag.length || tag === "—") continue
            counts[tag] = (counts[tag] || 0) + 1
        }
        var tags = []
        var maximum = 1
        for (var key in counts) maximum = Math.max(maximum, counts[key])
        for (var key in counts)
            tags.push({ tag: key, count: counts[key], ratio: counts[key] / maximum })
        tags.sort(function(a, b) { return b.count - a.count })
        return tags
    }

    function coreExecutableInfo(key) {
        var list = coreDeck.coreExecutables
        for (var i = 0; i < list.length; ++i) {
            var name = String(list[i].name || "").toLowerCase()
            if (name.indexOf(key) >= 0) return list[i]
        }
        return ({ installed: false, path: "" })
    }
    function instancesUsingCore(key) {
        var names = []
        for (var i = 0; i < coreDeck.instances.length; ++i) {
            var coreName = String(coreDeck.instances[i].core || "").toLowerCase()
            if (coreName.indexOf(key) >= 0) names.push(coreDeck.instances[i].name)
        }
        return names.length ? names.join(", ") : "No Instances assigned"
    }

    function profileInstance(profileId) {
        return coreDeck.instances.find(function(instance) {
            return instance.profileId === profileId
        }) || null
    }

    function visibleProfileServers() {
        var items = coreDeck.selectedProfileServers.filter(function(server) {
            return !server.subscription && (profileSearchText.length === 0 ||
                server.name.toLowerCase().indexOf(profileSearchText.toLowerCase()) >= 0 ||
                server.address.toLowerCase().indexOf(profileSearchText.toLowerCase()) >= 0)
        })
        var mode = profileServerSortMode
        if (mode === "Manual order") return items
        items.sort(function(a, b) {
            if (!!a.pinned !== !!b.pinned) return a.pinned ? -1 : 1
            if (a.pinned && b.pinned) return Number(a.pinnedOrder || 0) - Number(b.pinnedOrder || 0)
            var av = -1, bv = -1
            if (mode === "TCP ping") { av = Number(a.pingMs); bv = Number(b.pingMs) }
            else if (mode === "Real delay") { av = Number(a.realLatencyMs); bv = Number(b.realLatencyMs) }
            else if (mode === "Download speed") { av = Number(a.downloadMbps); bv = Number(b.downloadMbps) }
            else if (mode === "Last tested") { av = Number(a.lastTestedAt); bv = Number(b.lastTestedAt) }
            var aValid = isFinite(av) && av >= 0
            var bValid = isFinite(bv) && bv >= 0
            if (aValid !== bValid) return aValid ? -1 : 1
            if (!aValid) return Number(a.sortOrder || 0) - Number(b.sortOrder || 0)
            if (mode === "Download speed" || mode === "Last tested") return bv - av
            return av - bv
        })
        return items
    }

    function protocolAccent(protocolName) {
        var protocol = String(protocolName || "").toLowerCase()
        if (protocol === "shadowsocks" || protocol === "wireguard") return success
        if (protocol === "hysteria2" || protocol === "tuic" || protocol === "shadowtls" || protocol === "ssh") return warn
        if (protocol === "socks" || protocol === "http") return textSecondary
        return accentText
    }

    function instanceStateColor(state) {
        if (state === "Running") return success
        if (state === "Starting" || state === "Stopping") return warn
        if (state === "Failed") return danger
        return textMuted
    }

    function instanceStateSoftColor(state) {
        if (state === "Running") return successSoft
        if (state === "Starting" || state === "Stopping") return warningSoft
        if (state === "Failed") return dangerSoft
        return surface2
    }

    function movePinnedServer(serverId, offset) {
        var ids = coreDeck.selectedProfileServers.filter(function(server) { return server.pinned }).map(function(server) { return server.id })
        var index = ids.indexOf(serverId)
        var target = index + offset
        if (index < 0 || target < 0 || target >= ids.length) return
        var value = ids[index]
        ids[index] = ids[target]
        ids[target] = value
        coreDeck.reorderPinnedServersFromUi(ids)
    }


    function popupContextMenu(menu, anchorItem, x, y) {
        if (!menu || !anchorItem)
            return
        menu.openAt(anchorItem, x, y)
    }

    function showAbout() { aboutDialog.open() }
    function backupDataArchive() { backupFileDialog.open() }
    function restoreDataArchive() { restoreFileDialog.open() }
    function openInstanceLogs(id) {
        logsSelectedInstanceId = id || ""
        logsActiveTab = "Core output"
        logsPaused = false
        if (logsSelectedInstanceId.length) coreDeck.selectInstanceFromUi(logsSelectedInstanceId)
        pageName = "Logs"
        coreDeck.openPageFromUi(6)
        refreshLogView()
    }
    function refreshLogView() {
        if (logsActiveTab === "CoreDeck events") {
            logsRawText = coreDeck.applicationLogsFromUi()
        } else if (logsSelectedInstanceId.length) {
            logsRawText = logsActiveTab === "Access log"
                ? coreDeck.instanceAccessLogsFromUi(logsSelectedInstanceId)
                : coreDeck.instanceLogsFromUi(logsSelectedInstanceId)
        } else {
            var chunks = []
            for (var i = 0; i < coreDeck.instances.length; ++i) {
                var instance = coreDeck.instances[i]
                chunks.push("=== " + instance.name + " ===")
                chunks.push(logsActiveTab === "Access log"
                    ? coreDeck.instanceAccessLogsFromUi(instance.id)
                    : coreDeck.instanceLogsFromUi(instance.id))
            }
            logsRawText = chunks.join("\n")
        }
        applyLogFilters()
    }
    function applyLogFilters() {
        var filter = logsFilterText.trim()
        var matcher = null
        if (filter.length) {
            try { matcher = new RegExp(filter, "i") } catch (error) { matcher = null }
        }
        var visible = []
        var lines = logsRawText.split("\n")
        if (lines.length > 5000) lines = lines.slice(lines.length - 5000)
        for (var i = 0; i < lines.length; ++i) {
            var line = lines[i]
            if (filter.length) {
                if (matcher ? !matcher.test(line) : line.toLowerCase().indexOf(filter.toLowerCase()) < 0)
                    continue
            }
            var levelMatch = line.match(/\[(TRACE|DEBUG|INFO|WARN|WARNING|ERROR)\]/i)
            if (levelMatch) {
                var level = levelMatch[1].toUpperCase()
                if (level === "WARNING") level = "WARN"
                if (level === "TRACE" && !logsTraceEnabled) continue
                if (level === "DEBUG" && !logsDebugEnabled) continue
                if (level === "INFO" && !logsInfoEnabled) continue
                if (level === "WARN" && !logsWarnEnabled) continue
                if (level === "ERROR" && !logsErrorEnabled) continue
            }
            visible.push(line)
        }
        logsDisplayText = visible.join("\n")
        logsStatus = filter.length && matcher === null ? "Invalid regular expression; using plain-text search." : ""
    }
    function openSubscriptionEditor(id) {
        editingSubscriptionId = id || ""
        var item = coreDeck.selectedProfileSubscriptions.find(function(subscription) { return subscription.id === editingSubscriptionId })
        subscriptionNameField.text = item ? item.name : ""
        subscriptionUrlField.text = item ? item.url : ""
        subscriptionIntervalField.value = item ? item.intervalMinutes : 360
        subscriptionEnabledField.checked = item ? item.enabled : true
        subscriptionEditorDialog.title = item ? "Edit Subscription" : "Add Subscription"
        subscriptionEditorDialog.open()
    }
    function importProxyChainArchive() { chainImportFileDialog.open() }
    function exportProxyChainArchive(profileId, chainId) {
        exportingChainProfileId = profileId
        exportingChainId = chainId
        chainExportFileDialog.currentFile = "file:///proxy-chain.coredeck-chain.json"
        chainExportFileDialog.open()
    }
    function importProfileArchive() { profileImportFileDialog.open() }
    function exportProfileArchive(profileId) {
        exportingProfileId = profileId
        var profile = coreDeck.profiles.find(function(item) { return item.id === profileId })
        var safeName = profile ? profile.name.trim().replace(/[^A-Za-z0-9._-]+/g, "-") : "profile"
        profileExportFileDialog.currentFile = "file:///" + safeName + ".coredeck-profile.json"
        profileExportFileDialog.open()
    }
    function addServer(type) {
        if (type === "chain") serverEditorDialog.openForCreate("chain")
        else if (type === "import") importServersDialog.openForCreate()
        else serverEditorDialog.openForCreate(type)
    }
    function createProfile() {
        editingProfileId = ""
        profileNameField.text = ""
        profileEditorDialog.title = "Create Profile"
        profileEditorDialog.open()
    }
    function renameProfile(id) {
        var profile = coreDeck.profiles.find(function(item) { return item.id === id })
        if (!profile) return
        editingProfileId = id
        profileNameField.text = profile.name
        profileEditorDialog.title = "Rename Profile"
        profileEditorDialog.open()
    }

    function duplicateProfile(id) {
        coreDeck.duplicateProfileFromUi(id)
        pageName = "Profile"
    }
    function openDnsRouting(id) {
        var targetId = id || coreDeck.selectedInstanceId
        if (!targetId) return
        coreDeck.selectInstanceFromUi(targetId)
        var data = coreDeck.instanceDnsRoutingData(targetId)
        if (!data.id) return
        dnsEditingInstanceId = targetId
        dnsInstanceName.text = data.name
        dnsJsonField.text = data.dnsJson
        routingJsonField.text = data.routingJson
        
        dnsRoutingDialog.open()
    }
    function confirmDeleteServer(id) {
        pendingDeleteServerId = id
        serverDeleteDialog.open()
    }
    function confirmDeleteInstance(id) {
        pendingDeleteInstanceId = id
        instanceDeleteDialog.open()
    }
    function confirmDeleteProfile(id) {
        pendingDeleteProfileId = id
        profileDeleteDialog.open()
    }

    function editInstance(id) {
        pageName = "Instances"
        coreDeck.openPageFromUi(1)
        coreDeck.selectInstanceFromUi(id)
        Qt.callLater(function() { window.loadSelectedInstance() })
    }

    function loadSelectedInstance() {
        var data = coreDeck.selectedInstanceData
        if (!data || !data.id) return
        loadedInstanceId = data.id
        instanceNameField.text = data.name
        profileField.currentIndex = coreDeck.profiles.findIndex(function(profile) { return profile.id === data.profileId })
        coreDeck.selectProfileForInstanceFromUi(data.profileId)
        serverField.currentIndex = serverField.model.findIndex(function(server) { return server.id === data.serverId })
        coreField.currentIndex = data.core === "sing-box" ? 1 : 0
        socksPortField.text = String(data.socksPort)
        httpPortField.text = String(data.httpPort)
        autoStartField.checked = data.autoStart
    }

    property string loadedInstanceId: ""
    function formatBytes(value) {
        if (value >= 1073741824) return (value / 1073741824).toFixed(2) + " GB"
        if (value >= 1048576) return (value / 1048576).toFixed(1) + " MB"
        if (value >= 1024) return (value / 1024).toFixed(1) + " KB"
        return value + " B"
    }
    function themeTokensJson() {
        return JSON.stringify({
            theme: pendingTheme,
            accent: pendingAccent,
            density: coreDeck.appSettings.density,
            uiFont: coreDeck.appSettings.uiFont,
            codeFont: coreDeck.appSettings.codeFont,
            cornerRadius: coreDeck.appSettings.cornerRadius,
            uiScale: coreDeck.appSettings.uiScale,
            tokens: {
                background: String(pendingPalette.background),
                panel: String(pendingPalette.panel),
                surface: String(pendingPalette.surface),
                secondarySurface: String(pendingPalette.secondarySurface),
                border: String(pendingPalette.border),
                borderStrong: String(pendingPalette.borderStrong),
                text: String(pendingPalette.text),
                secondaryText: String(pendingPalette.secondaryText),
                muted: String(pendingPalette.muted),
                accentText: String(previewAccentText()),
                onAccent: String(previewOnAccent()),
                success: String(pendingPalette.success),
                successSoft: String(pendingPalette.successSoft),
                warning: String(pendingPalette.warning),
                warningSoft: String(pendingPalette.warningSoft),
                danger: String(pendingPalette.danger),
                dangerSoft: String(pendingPalette.dangerSoft),
                sunken: String(pendingPalette.sunken),
                amber: String(pendingPalette.amber),
                accentSoft: String(previewAccentSoft()),
                accentRing: String(previewAccentRing())
            }
        }, null, 2)
    }

    Item {
        id: contentRoot
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
    ColumnLayout {
        width: parent.width / window.uiScaleFactor
        height: parent.height / window.uiScaleFactor
        transform: Scale {
            origin.x: 0
            origin.y: 0
            xScale: window.uiScaleFactor
            yScale: window.uiScaleFactor
        }
        spacing: 0

        ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0


        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            color: panel
            border.color: line
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 10
                Rectangle { width: 28; height: 28; radius: 8; color: accent
                    Text { anchors.centerIn: parent; text: "◇"; color: onAccent; font.pixelSize: 17; font.bold: true }
                }
                Text { text: "CoreDeck"; color: textPrimary; font.bold: true; font.pixelSize: 15 }
                Rectangle { radius: 4; color: card; border.color: line; height: 24; width: 150
                    Text { anchors.centerIn: parent; text: "v0.2  ·  Multi-Instance Engine"; color: textMuted; font.pixelSize: 10 }
                }
                Item {
                    Layout.fillWidth: true
                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.LeftButton; onPressed: coreDeck.startWindowDrag() }
                }
                Text { text: "↑ " + window.formatBytes(coreDeck.dashboardTraffic.uploadRate) + "/s  ·  ↓ " + window.formatBytes(coreDeck.dashboardTraffic.downloadRate) + "/s"; color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 11 }
                Rectangle { radius: 999; color: "transparent"; border.color: line; height: 30; Layout.preferredWidth: 250
                    RowLayout { anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12; spacing: 8
                        Rectangle { width: 7; height: 7; radius: 4; color: coreDeck.selectedInstanceData.state === "Running" ? success : (coreDeck.selectedInstanceData.state === "Failed" ? danger : (coreDeck.selectedInstanceData.state === "Starting" || coreDeck.selectedInstanceData.state === "Stopping" ? warn : textMuted)) }
                        Text { Layout.fillWidth: true; text: "Focused: " + (coreDeck.selectedInstanceData.name || "No instance") + " · " + (coreDeck.selectedInstanceData.core || "—") + " · SOCKS " + (coreDeck.selectedInstanceData.socksPort || "—"); color: textMuted; font.pixelSize: 10; elide: Text.ElideRight }
                    }
                }
                ToolButton {
                    text: "—"
                    Accessible.name: "Minimize"
                    onClicked: coreDeck.minimizeWindow()
                    contentItem: Text { text: parent.text; color: textMuted; font.pixelSize: 17; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
                ToolButton {
                    text: "□"
                    Accessible.name: "Maximize or restore"
                    onClicked: coreDeck.toggleMaximizeWindow()
                    contentItem: Text { text: parent.text; color: textMuted; font.pixelSize: 14; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
                ToolButton {
                    text: "×"
                    Accessible.name: "Close"
                    onClicked: coreDeck.closeWindow()
                    contentItem: Text { text: parent.text; color: danger; font.pixelSize: 18; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            Rectangle {
                id: applicationSidebar
                Layout.preferredWidth: compactSidebar ? 64 : 240
                Layout.minimumWidth: compactSidebar ? 64 : 240
                Layout.maximumWidth: compactSidebar ? 64 : 240
                Layout.fillHeight: true
                color: panel
                border.color: line
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: compactSidebar ? 8 : 14
                    spacing: 12

                    // Focused instance card — follows the supplied Sidebar artboard.
                    Rectangle {
                        visible: !compactSidebar
                        Layout.fillWidth: true
                        Layout.preferredHeight: 178
                        radius: 12
                        color: card
                        border.color: line

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 9

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text {
                                    text: "FOCUSED INSTANCE"
                                    color: textMuted
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                    font.letterSpacing: 0.6
                                }
                                Item { Layout.fillWidth: true }
                                Rectangle {
                                    radius: 999
                                    color: coreDeck.selectedInstanceData.state === "Running" ? successSoft
                                           : (coreDeck.selectedInstanceData.state === "Starting" || coreDeck.selectedInstanceData.state === "Stopping" ? warningSoft
                                           : (coreDeck.selectedInstanceData.state === "Failed" ? dangerSoft : surface2))
                                    implicitWidth: focusedState.implicitWidth + 16
                                    height: 21
                                    Text {
                                        id: focusedState
                                        anchors.centerIn: parent
                                        text: String(coreDeck.selectedInstanceData.state || (coreDeck.selectedInstanceData.running ? "Running" : "Stopped")).toUpperCase()
                                        color: coreDeck.selectedInstanceData.running ? success : textMuted
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                    }
                                }
                            }

                            ComboBox {
                                id: activeInstanceBox
                                Layout.fillWidth: true
                                implicitHeight: 38
                                model: coreDeck.instances
                                textRole: "name"
                                valueRole: "id"
                                displayText: currentIndex >= 0 ? currentText : "No instances"
                                Component.onCompleted: currentIndex = coreDeck.instances.findIndex(function(instance) { return instance.id === coreDeck.selectedInstanceId })
                                onActivated: coreDeck.selectInstanceFromUi(currentValue)
                                contentItem: Text {
                                    leftPadding: 10
                                    rightPadding: 26
                                    text: activeInstanceBox.displayText
                                    color: textPrimary
                                    font.pixelSize: 13
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                                indicator: Text {
                                    text: "⌄"
                                    color: textMuted
                                    font.pixelSize: 15
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                background: Rectangle {
                                    radius: 8
                                    color: sunken
                                    border.width: 1
                                    border.color: borderStrong
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "SOCKS " + (coreDeck.selectedInstanceData.socksPort || "—")
                                      + "   ·   HTTP " + (coreDeck.selectedInstanceData.httpPort || "—")
                                color: textSecondary
                                font.family: window.codeFontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Button {
                                    text: coreDeck.selectedInstanceData.state === "Starting" ? "Starting…" : "Start"
                                    Layout.fillWidth: true
                                    implicitHeight: 36
                                    enabled: activeInstanceBox.currentIndex >= 0
                                             && (coreDeck.selectedInstanceData.state === "Stopped" || coreDeck.selectedInstanceData.state === "Failed")
                                    onClicked: if (activeInstanceBox.currentIndex >= 0) coreDeck.startInstanceFromUi(coreDeck.instances[activeInstanceBox.currentIndex].id)
                                    background: Rectangle { radius: 8; color: successSoft; border.color: success }
                                    contentItem: Text { text: parent.text; color: success; font.pixelSize: 12; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                                Button {
                                    text: coreDeck.selectedInstanceData.state === "Stopping" ? "Stopping…" : "Stop"
                                    Layout.fillWidth: true
                                    implicitHeight: 36
                                    enabled: activeInstanceBox.currentIndex >= 0
                                             && (coreDeck.selectedInstanceData.state === "Running" || coreDeck.selectedInstanceData.state === "Starting")
                                    onClicked: if (activeInstanceBox.currentIndex >= 0) coreDeck.stopInstanceFromUi(coreDeck.instances[activeInstanceBox.currentIndex].id)
                                    background: Rectangle { radius: 8; color: dangerSoft; border.color: danger }
                                    contentItem: Text { text: parent.text; color: danger; font.pixelSize: 12; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                                ToolButton {
                                    text: "↻"
                                    implicitWidth: 36
                                    implicitHeight: 36
                                    Accessible.name: "Restart focused instance"
                                    enabled: activeInstanceBox.currentIndex >= 0
                                    onClicked: if (activeInstanceBox.currentIndex >= 0) coreDeck.restartInstanceFromUi(coreDeck.instances[activeInstanceBox.currentIndex].id)
                                    background: Rectangle { radius: 8; color: surface2; border.color: borderStrong }
                                    contentItem: Text { text: parent.text; color: textSecondary; font.pixelSize: 17; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                            }
                        }
                    }

                    SidebarNavItem {
                        visible: compactSidebar
                        Layout.fillWidth: true
                        compact: true
                        accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                        primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                        label: "Focused instance"; iconName: "focus"
                        onActivated: { pageName = "Instances"; coreDeck.openPageFromUi(1) }
                    }

                    // The navigation scrolls independently; the action footer remains anchored.
                    Flickable {
                        id: sidebarNavigationScroll
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: width
                        contentHeight: sidebarNavigation.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColumnLayout {
                            id: sidebarNavigation
                            width: sidebarNavigationScroll.width
                            spacing: 3

                            Label {
                                visible: !compactSidebar
                                text: "RUNTIME"
                                color: textMuted
                                font.pixelSize: 11
                                font.weight: Font.Bold
                                font.letterSpacing: 1.0
                                Layout.leftMargin: 12
                                Layout.topMargin: 3
                                Layout.bottomMargin: 3
                            }
                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Dashboard"; iconName: "dashboard"
                                active: pageName === "Dashboard"
                                onActivated: { pageName = "Dashboard"; coreDeck.openPageFromUi(0) }
                            }

                            Item {
                                Layout.fillWidth: true
                                implicitHeight: 38
                                SidebarNavItem {
                                    anchors.fill: parent
                                    compact: compactSidebar
                                    accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                    primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                    label: "Instances"; iconName: "instances"
                                    active: pageName === "Instances"
                                    badgeText: String(coreDeck.instances.length)
                                    expandable: true
                                    expanded: instancesExpanded
                                    onActivated: {
                                        instancesExpanded = !instancesExpanded
                                        pageName = "Instances"
                                        coreDeck.openPageFromUi(1)
                                    }
                                }
                                CoreDeckMenu { popupLayer: windowPopupLayer;
                                    id: instancesSectionMenu
                                    menuSurface: card; menuBorder: borderStrong; menuText: textPrimary
                                    menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent
                                    CoreDeckMenuItem { text: "New Instance…"; onTriggered: coreDeck.addInstanceFromUi() }
                                    CoreDeckMenuItem { text: "Start All"; onTriggered: coreDeck.startAllFromUi() }
                                    CoreDeckMenuItem { text: "Stop All"; onTriggered: coreDeck.stopAllFromUi() }
                                    CoreDeckMenuItem { text: "Open Instances"; onTriggered: { pageName = "Instances"; instancesExpanded = true; coreDeck.openPageFromUi(1) } }
                                }
                                MouseArea {
                                    id: instancesSectionContextAnchor
                                    anchors.fill: parent
                                    acceptedButtons: Qt.RightButton
                                    z: 2
                                    onClicked: function(mouse) {
                                        window.popupContextMenu(instancesSectionMenu, instancesSectionContextAnchor, mouse.x, mouse.y)
                                    }
                                }
                            }

                            Repeater {
                                model: !compactSidebar && instancesExpanded ? coreDeck.instances : []
                                delegate: ItemDelegate {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 18
                                    implicitHeight: 34
                                    highlighted: modelData.id === coreDeck.selectedInstanceId
                                    hoverEnabled: true
                                    background: Rectangle {
                                        radius: 7
                                        color: parent.highlighted ? accentSoft : (parent.hovered ? surface2 : "transparent")
                                        border.width: parent.highlighted ? 1 : 0
                                        border.color: parent.highlighted ? accentRing : "transparent"
                                    }
                                    onClicked: {
                                        pageName = "Instances"
                                        coreDeck.openPageFromUi(1)
                                        coreDeck.selectInstanceFromUi(modelData.id)
                                        window.loadSelectedInstance()
                                    }
                                    contentItem: RowLayout {
                                        spacing: 8
                                        Item { width: 7 }
                                        Rectangle { width: 7; height: 7; radius: 4; color: modelData.running ? success : textMuted }
                                        Text {
                                            text: modelData.name
                                            color: modelData.id === coreDeck.selectedInstanceId ? accentText : textPrimary
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: ":" + modelData.socksPort
                                            color: textMuted
                                            font.family: window.codeFontFamily
                                            font.pixelSize: 10
                                        }
                                    }
                                    InstanceContextMenu { popupLayer: windowPopupLayer;
                                        id: instanceSidebarMenu
                                        instanceData: modelData
                                        menuSurface: card; menuBorder: borderStrong; menuText: textPrimary
                                        menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent
                                        onOpenRequested: { pageName = "Dashboard"; coreDeck.openPageFromUi(0); coreDeck.selectInstanceFromUi(modelData.id) }
                                        onAddServerRequested: { coreDeck.openProfileFromUi(modelData.profileId); pageName = "Profile"; serverEditorDialog.openForCreate() }
                                        onStartRequested: coreDeck.startInstanceFromUi(modelData.id)
                                        onStopRequested: coreDeck.stopInstanceFromUi(modelData.id)
                                        onRestartRequested: coreDeck.restartInstanceFromUi(modelData.id)
                                        onEditRequested: window.editInstance(modelData.id)
                                        onDuplicateRequested: coreDeck.duplicateInstanceFromUi(modelData.id)
                                        onAutoStartRequested: coreDeck.toggleInstanceAutoStartFromUi(modelData.id)
                                        onDnsRoutingRequested: window.openDnsRouting(modelData.id)
                                        onLogsRequested: window.openInstanceLogs(modelData.id)
                                        onRemoveRequested: window.confirmDeleteInstance(modelData.id)
                                    }
                                    MouseArea {
                                        id: instanceSidebarContextAnchor
                                        anchors.fill: parent
                                        acceptedButtons: Qt.RightButton
                                        z: 2
                                        onClicked: function(mouse) {
                                            window.popupContextMenu(instanceSidebarMenu, instanceSidebarContextAnchor, mouse.x, mouse.y)
                                        }
                                    }
                                }
                            }

                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Traffic Monitor"; iconName: "traffic"
                                active: pageName === "Traffic Monitor"
                                onActivated: { pageName = "Traffic Monitor"; coreDeck.openPageFromUi(5) }
                            }
                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Logs"; iconName: "logs"
                                active: pageName === "Logs"
                                onActivated: window.openInstanceLogs("")
                            }

                            Label {
                                visible: !compactSidebar
                                text: "CONFIGURE"
                                color: textMuted
                                font.pixelSize: 11
                                font.weight: Font.Bold
                                font.letterSpacing: 1.0
                                Layout.leftMargin: 12
                                Layout.topMargin: 12
                                Layout.bottomMargin: 3
                            }
                            Item {
                                Layout.fillWidth: true
                                implicitHeight: 38
                                SidebarNavItem {
                                    anchors.fill: parent
                                    compact: compactSidebar
                                    accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                    primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                    label: "Profiles & Servers"; iconName: "profiles"
                                    active: pageName === "Profile"
                                    badgeText: String(coreDeck.profiles.length)
                                    expandable: true
                                    expanded: profilesExpanded
                                    onActivated: {
                                        profilesExpanded = !profilesExpanded
                                        if (coreDeck.profiles.length > 0) {
                                            pageName = "Profile"
                                            coreDeck.openProfileFromUi(coreDeck.selectedProfileId || coreDeck.profiles[0].id)
                                        }
                                    }
                                }
                                CoreDeckMenu { popupLayer: windowPopupLayer;
                                    id: profilesSectionMenu
                                    menuSurface: card; menuBorder: borderStrong; menuText: textPrimary
                                    menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent
                                    CoreDeckMenuItem { text: "New Profile…"; onTriggered: window.createProfile() }
                                    CoreDeckMenuItem { text: "Import Profile…"; onTriggered: window.importProfileArchive() }
                                    CoreDeckMenuItem { text: "Export Selected Profile…"; enabled: coreDeck.selectedProfileId !== ""; onTriggered: window.exportProfileArchive(coreDeck.selectedProfileId) }
                                    CoreDeckMenuItem { text: "Test All Servers"; enabled: coreDeck.selectedProfileId !== ""; onTriggered: coreDeck.testProfileFromUi(coreDeck.selectedProfileId) }
                                    CoreDeckMenuItem { text: "Open Profiles"; onTriggered: { pageName = "Profile"; profilesExpanded = true; if (coreDeck.profiles.length > 0) coreDeck.openProfileFromUi(coreDeck.selectedProfileId || coreDeck.profiles[0].id) } }
                                }
                                MouseArea {
                                    id: profilesSectionContextAnchor
                                    anchors.fill: parent
                                    acceptedButtons: Qt.RightButton
                                    z: 2
                                    onClicked: function(mouse) {
                                        window.popupContextMenu(profilesSectionMenu, profilesSectionContextAnchor, mouse.x, mouse.y)
                                    }
                                }
                            }

                            Repeater {
                                model: !compactSidebar && profilesExpanded ? coreDeck.profiles : []
                                delegate: ItemDelegate {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 18
                                    implicitHeight: 34
                                    highlighted: modelData.id === coreDeck.selectedProfileId
                                    hoverEnabled: true
                                    background: Rectangle {
                                        radius: 7
                                        color: parent.highlighted ? accentSoft : (parent.hovered ? surface2 : "transparent")
                                        border.width: parent.highlighted ? 1 : 0
                                        border.color: parent.highlighted ? accentRing : "transparent"
                                    }
                                    onClicked: {
                                        pageName = "Profile"
                                        profileServersVisible = false
                                        coreDeck.openProfileFromUi(modelData.id)
                                    }
                                    contentItem: RowLayout {
                                        spacing: 8
                                        Item { width: 7 }
                                        Rectangle { width: 6; height: 6; radius: 2; color: modelData.id === coreDeck.selectedProfileId ? accent : textMuted }
                                        Text {
                                            text: modelData.name
                                            color: modelData.id === coreDeck.selectedProfileId ? accentText : textPrimary
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                    }
                                    CoreDeckMenu { popupLayer: windowPopupLayer;
                                        id: profileMenu
                                        menuSurface: card; menuBorder: borderStrong; menuText: textPrimary
                                        menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent
                                        CoreDeckMenuItem { text: "Open Profile"; onTriggered: { pageName = "Profile"; profileServersVisible = false; coreDeck.openProfileFromUi(modelData.id) } }
                                        CoreDeckMenuItem { text: "Rename Profile"; onTriggered: window.renameProfile(modelData.id) }
                                        CoreDeckMenuItem { text: "Duplicate Profile"; onTriggered: window.duplicateProfile(modelData.id) }
                                        CoreDeckMenuItem { text: "Import Proxy Chain…"; onTriggered: { coreDeck.openProfileFromUi(modelData.id); window.importProxyChainArchive() } }
                                        CoreDeckMenuItem { text: "Paste servers from clipboard"; onTriggered: { coreDeck.openProfileFromUi(modelData.id); coreDeck.pasteServersFromUi() } }
                                        CoreDeckMenuItem { text: "Test All Servers"; onTriggered: coreDeck.testProfileFromUi(modelData.id) }
                                        CoreDeckMenuItem { text: "Export Profile…"; onTriggered: window.exportProfileArchive(modelData.id) }
                                        CoreDeckMenuItem { text: "Import Profile…"; onTriggered: window.importProfileArchive() }
                                        CoreDeckMenuSeparator {}
                                        CoreDeckMenuItem { text: "Delete Profile"; onTriggered: window.confirmDeleteProfile(modelData.id) }
                                    }
                                    MouseArea {
                                        id: profileSidebarContextAnchor
                                        anchors.fill: parent
                                        acceptedButtons: Qt.RightButton
                                        z: 2
                                        onClicked: function(mouse) {
                                            window.popupContextMenu(profileMenu, profileSidebarContextAnchor, mouse.x, mouse.y)
                                        }
                                    }
                                }
                            }

                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Config Editor"; iconName: "config"
                                active: pageName === "Config Editor"
                                onActivated: {
                                    pageName = "Config Editor"
                                    configEditorSelectedInstance = coreDeck.selectedInstanceId || (coreDeck.instances.length ? coreDeck.instances[0].id : "")
                                    coreDeck.openPageFromUi(8)
                                    coreDeck.openConfigEditorFromUi(configEditorSelectedInstance, configEditorSelectedMode)
                                    configEditorText = coreDeck.configEditorJson
                                }
                            }
                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Core Manager"; iconName: "cores"
                                active: pageName === "Core Manager"
                                onActivated: { pageName = "Core Manager"; coreDeck.openPageFromUi(4) }
                            }

                            Label {
                                visible: !compactSidebar
                                text: "APP"
                                color: textMuted
                                font.pixelSize: 11
                                font.weight: Font.Bold
                                font.letterSpacing: 1.0
                                Layout.leftMargin: 12
                                Layout.topMargin: 12
                                Layout.bottomMargin: 3
                            }
                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Settings"; iconName: "settings"
                                active: pageName === "Settings"
                                onActivated: { pageName = "Settings"; coreDeck.openPageFromUi(7) }
                            }
                            SidebarNavItem {
                                compact: compactSidebar
                                accentColor: accentText; accentBackground: accentSoft; hoverBackground: surface2
                                primaryText: textPrimary; mutedText: textMuted; activeBorder: accentRing
                                label: "Appearance"; iconName: "appearance"
                                active: pageName === "Appearance"
                                onActivated: { pageName = "Appearance"; coreDeck.openPageFromUi(9) }
                            }
                        }
                    }

                    ColumnLayout {
                        visible: !compactSidebar
                        Layout.fillWidth: true
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Button {
                                text: "Start all"
                                Layout.fillWidth: true
                                implicitHeight: 36
                                onClicked: coreDeck.startAllFromUi()
                                background: Rectangle { radius: 8; color: successSoft; border.color: success }
                                contentItem: Text { text: parent.text; color: success; font.pixelSize: 12; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                            Button {
                                text: "Stop all"
                                Layout.fillWidth: true
                                implicitHeight: 36
                                onClicked: coreDeck.stopAllFromUi()
                                background: Rectangle { radius: 8; color: dangerSoft; border.color: danger }
                                contentItem: Text { text: parent.text; color: danger; font.pixelSize: 12; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: coreDeck.instances.filter(function(instance) { return instance.running }).length
                                  + " / " + coreDeck.instances.length + " instances running"
                            color: textMuted
                            font.pixelSize: 11
                        }
                    }

                    RowLayout {
                        visible: compactSidebar
                        Layout.fillWidth: true
                        spacing: 6
                        ToolButton {
                            Layout.fillWidth: true
                            text: "▶"
                            Accessible.name: "Start all instances"
                            ToolTip.text: "Start all"
                            onClicked: coreDeck.startAllFromUi()
                            background: Rectangle { radius: 7; color: successSoft; border.color: success }
                            contentItem: Text { text: parent.text; color: success; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        ToolButton {
                            Layout.fillWidth: true
                            text: "■"
                            Accessible.name: "Stop all instances"
                            ToolTip.text: "Stop all"
                            onClicked: coreDeck.stopAllFromUi()
                            background: Rectangle { radius: 7; color: dangerSoft; border.color: danger }
                            contentItem: Text { text: parent.text; color: danger; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: page
                ScrollView {
                    anchors.fill: parent
                    visible: pageName === "Dashboard"
                    clip: true
                    padding: 28
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    ColumnLayout {
                        width: parent.width
                        spacing: 22
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout { spacing: 4; Text { text: "Dashboard"; color: textPrimary; font.pixelSize: 26; font.bold: true } Text { text: "Every instance runs its own core process, ports and outbound chain."; color: textMuted; font.pixelSize: 14 } }
                        Item { Layout.fillWidth: true }
                        Button { text: "Start all"; onClicked: coreDeck.startAllFromUi() }
                        Button { text: "Stop all"; onClicked: coreDeck.stopAllFromUi() }
                        Button { text: "+ New instance"; onClicked: coreDeck.addInstanceFromUi() }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: width > 1100 ? 4 : 2
                        columnSpacing: 10
                        rowSpacing: 10
                        Repeater {
                            model: [
                                { label: "INSTANCES", value: coreDeck.instances.length, detail: coreDeck.instances.map(function(i) { return i.name }).join(" · "), valueColor: textPrimary },
                                { label: "RUNNING", value: coreDeck.instances.filter(function(i) { return i.running }).length, detail: (coreDeck.instances.length - coreDeck.instances.filter(function(i) { return i.running }).length) + " stopped", valueColor: success },
                                { label: "SAVED SERVERS", value: coreDeck.profiles.reduce(function(n,p) { return n+p.serverCount }, 0), detail: coreDeck.profiles.reduce(function(n,p) { return n+p.subscriptionCount }, 0) + " subscriptions · " + coreDeck.profiles.reduce(function(n,p) { return n+p.manualCount }, 0) + " manual", valueColor: textPrimary },
                                { label: "TRAFFIC TODAY", value: window.formatBytes(coreDeck.dashboardDailyTraffic.totalBytes), detail: "↑ " + window.formatBytes(coreDeck.dashboardDailyTraffic.uploadedBytes) + " · ↓ " + window.formatBytes(coreDeck.dashboardDailyTraffic.downloadedBytes), valueColor: textPrimary }
                            ]
                            delegate: Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 108
                                color: card; border.color: line; radius: window.cardRadius
                                Column { anchors.fill: parent; anchors.margins: window.cardPadding; spacing: 5
                                    Text { text: modelData.label; color: textMuted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.6 }
                                    Text { text: modelData.value; color: modelData.valueColor; font.pixelSize: 30; font.bold: true }
                                    Text { text: modelData.detail; color: textMuted; font.pixelSize: 12; elide: Text.ElideRight }
                                }
                            }
                        }
                    }
                    RowLayout { Layout.fillWidth: true; Text { text: "YOUR INSTANCES"; color: textPrimary; font.pixelSize: 10; font.bold: true } Item { Layout.fillWidth: true } Text { text: "Manage instances →"; color: accent; font.pixelSize: 12 } }
                    GridView {
                        id: instancesGrid
                        property int columnCount: width < 620 ? 1 : (width < 900 ? 2 : (width < 1200 ? 3 : 4))
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(120, Math.ceil(Math.max(1, count) / columnCount) * cellHeight)
                        Layout.fillHeight: false
                        clip: true
                        cellWidth: Math.min(380, Math.max(300, (width - (columnCount - 1) * 12) / columnCount))
                        cellHeight: 292
                        model: coreDeck.instances
                        delegate: InstanceCard {
                            width: instancesGrid.cellWidth - 8
                            height: 280
                            instanceData: modelData
                            popupTarget: window
                            cardColor: card
                            borderColor: line
                            primaryText: textPrimary
                            secondaryText: textMuted
                            accentColor: accent
                            successColor: success
                            successSoftColor: successSoft
                            warningColor: warn
                            warningSoftColor: warningSoft
                            dangerColor: danger
                            dangerSoftColor: dangerSoft
                            neutralSoftColor: surface2
                            monoFont: window.codeFontFamily
                            cardPadding: window.cardPadding
                            cardRadius: window.cardRadius
                            onFocusRequested: { pageName = "Dashboard"; coreDeck.openPageFromUi(0); coreDeck.selectInstanceFromUi(instanceData.id) }
                            onStartRequested: coreDeck.startInstanceFromUi(instanceData.id)
                            onStopRequested: coreDeck.stopInstanceFromUi(instanceData.id)
                            onRestartRequested: coreDeck.restartInstanceFromUi(instanceData.id)
                            onTestRequested: coreDeck.testInstanceFromUi(instanceData.id)
                            onSpeedTestRequested: coreDeck.speedTestFromUi(instanceData.id)
                            onEditRequested: window.editInstance(instanceData.id)
                            onAddServerRequested: { coreDeck.openProfileFromUi(instanceData.profileId); pageName = "Profile"; serverEditorDialog.openForCreate() }
                            onDuplicateRequested: coreDeck.duplicateInstanceFromUi(instanceData.id)
                            onRemoveRequested: window.confirmDeleteInstance(instanceData.id)
                            onAutoStartRequested: coreDeck.toggleInstanceAutoStartFromUi(instanceData.id)
                            onLogsRequested: window.openInstanceLogs(instanceData.id)
                            onDnsRequested: window.openDnsRouting(instanceData.id)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "BANDWIDTH · ALL INSTANCES"; color: textMuted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.6 }
                        Item { Layout.fillWidth: true }
                        Text { text: "● Download"; color: accent; font.pixelSize: 9 }
                        Text { text: "● Upload"; color: amber; font.pixelSize: 9 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 2
                            Layout.preferredHeight: 250
                            radius: window.cardRadius
                            color: card
                            border.color: line
                            Canvas {
                                id: bandwidthChart
                                anchors.fill: parent
                                anchors.margins: 10
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)
                                    ctx.lineWidth = 1
                                    ctx.strokeStyle = line
                                    for (var grid = 1; grid <= 4; ++grid) {
                                        var gy = grid * height / 5
                                        ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(width, gy); ctx.stroke()
                                    }
                                    var sourceSamples = window.bandwidthHistory
                                    if (sourceSamples.length < 2) return
                                    var stride = Math.max(1, Math.ceil(sourceSamples.length / 180))
                                    var samples = []
                                    for (var sampleIndex = 0; sampleIndex < sourceSamples.length; sampleIndex += stride)
                                        samples.push(sourceSamples[sampleIndex])
                                    if (samples[samples.length - 1] !== sourceSamples[sourceSamples.length - 1])
                                        samples.push(sourceSamples[sourceSamples.length - 1])
                                    var maxRate = 1
                                    for (var i = 0; i < samples.length; ++i) maxRate = Math.max(maxRate, samples[i].up, samples[i].down)
                                    function drawSeries(key, color) {
                                        ctx.beginPath(); ctx.strokeStyle = color; ctx.lineWidth = 2
                                        for (var n = 0; n < samples.length; ++n) {
                                            var px = n * width / (samples.length - 1)
                                            var py = height - (samples[n][key] / maxRate) * (height - 8) - 4
                                            if (n === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py)
                                        }
                                        ctx.stroke()
                                    }
                                    drawSeries("down", accent)
                                    drawSeries("up", amber)
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 250
                            radius: window.cardRadius
                            color: card
                            border.color: line
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 6
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "RECENT EVENTS"; color: textPrimary; font.pixelSize: 10; font.bold: true }
                                    Item { Layout.fillWidth: true }
                                    Button { text: "Open logs"; onClicked: window.openInstanceLogs(coreDeck.selectedInstanceId) }
                                }
                                TextArea {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.WordWrap
                                    text: coreDeck.recentEvents
                                    color: textMuted
                                    font.pixelSize: 9
                                    background: Rectangle { color: "transparent" }
                                }
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        radius: window.cardRadius
                        color: card
                        border.color: line
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "PROXY CORES"; color: textPrimary; font.pixelSize: 9; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Button { text: "Open Core Manager"; onClicked: { pageName = "Core Manager"; coreDeck.openPageFromUi(4) } }
                            }
                            Repeater {
                                model: coreDeck.coreExecutables
                                delegate: RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.name; color: textPrimary; font.pixelSize: 10; Layout.preferredWidth: 110 }
                                    Text { text: modelData.installed ? "Ready" : "Not installed"; color: modelData.installed ? success : warn; font.pixelSize: 9; font.bold: true }
                                    Item { Layout.fillWidth: true }
                                    Text { text: modelData.installed ? modelData.path : "Install manually or use Core Manager"; color: textMuted; font.pixelSize: 9; elide: Text.ElideMiddle; Layout.maximumWidth: 480 }
                                }
                            }
                        }
                    }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 14
                    visible: pageName === "Profile"
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 3
                            Text { text: "Profiles"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "Each profile is an independent workspace. Select a profile to manage its servers and routing."; color: textMuted; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Button { text: "+ New profile"; onClicked: window.createProfile() }
                        Button { text: "Import Profile…"; onClicked: window.importProfileArchive() }
                    }
                    ListView {
                        id: profileCards
                        Layout.fillWidth: true
                        Layout.preferredHeight: 112
                        orientation: ListView.Horizontal
                        spacing: 10
                        clip: true
                        model: coreDeck.profiles
                        delegate: Rectangle {
                                width: 360
                                height: 108
                                radius: 10
                                color: modelData.id === coreDeck.selectedProfileId ? (lightTheme ? accentSoft : accentSoft) : card
                                border.width: modelData.id === coreDeck.selectedProfileId ? 1.5 : 1
                                border.color: modelData.id === coreDeck.selectedProfileId ? accent : line
                                MouseArea {
                                    anchors.fill: parent
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    id: profileCardContextAnchor
                                    onClicked: function(mouse) {
                                        if (mouse.button === Qt.RightButton) {
                                            window.popupContextMenu(profileCardMenu, profileCardContextAnchor, mouse.x, mouse.y)
                                        } else {
                                            coreDeck.openProfileFromUi(modelData.id)
                                            profileTab = "Manual"
                                            profileSearchText = ""
                                        }
                                    }
                                }
                                CoreDeckMenu { popupLayer: windowPopupLayer; menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent;
                                    id: profileCardMenu
                                    CoreDeckMenuItem { text: "Open Profile"; onTriggered: { coreDeck.openProfileFromUi(modelData.id); profileTab = "Manual"; profileSearchText = "" } }
                                    CoreDeckMenuItem {
                                        text: "Open assigned Instance"
                                        enabled: !!window.profileInstance(modelData.id)
                                        onTriggered: window.editInstance(window.profileInstance(modelData.id).id)
                                    }
                                    CoreDeckMenuItem { text: "Rename Profile"; onTriggered: window.renameProfile(modelData.id) }
                                    CoreDeckMenuItem { text: "Duplicate Profile"; onTriggered: window.duplicateProfile(modelData.id) }
                                    CoreDeckMenuItem { text: "Import Proxy Chain…"; onTriggered: { coreDeck.openProfileFromUi(modelData.id); window.importProxyChainArchive() } }
                                    CoreDeckMenuItem { text: "Paste servers from clipboard"; onTriggered: { coreDeck.openProfileFromUi(modelData.id); coreDeck.pasteServersFromUi() } }
                                    CoreDeckSubmenu {
                                        title: "Test all servers"
                                        CoreDeckMenuItem { text: "TCP connect"; onTriggered: coreDeck.testProfileFromUi(modelData.id, "tcp") }
                                        CoreDeckMenuItem { text: "Real HTTP delay"; onTriggered: coreDeck.testProfileFromUi(modelData.id, "real") }
                                        CoreDeckMenuItem { text: "Download speed"; onTriggered: coreDeck.testProfileFromUi(modelData.id, "speed") }
                                    }
                                    CoreDeckMenuItem { text: "Export Profile…"; onTriggered: window.exportProfileArchive(modelData.id) }
                                    CoreDeckMenuItem { text: "Import Profile…"; onTriggered: window.importProfileArchive() }
                                    CoreDeckMenuSeparator {}
                                    CoreDeckMenuItem { text: "Delete Profile"; onTriggered: window.confirmDeleteProfile(modelData.id) }
                                }
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: window.cardPadding
                                    spacing: 5
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.name; color: textPrimary; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Rectangle {
                                            radius: 5
                                            color: profileInstance(modelData.id) ? window.instanceStateSoftColor(profileInstance(modelData.id).state) : surface2
                                            border.color: profileInstance(modelData.id) ? window.instanceStateColor(profileInstance(modelData.id).state) : line
                                            Layout.preferredHeight: 20
                                            Layout.preferredWidth: 76
                                            Text {
                                                anchors.centerIn: parent
                                                text: profileInstance(modelData.id) ? (profileInstance(modelData.id).running ? "RUNNING" : profileInstance(modelData.id).state.toUpperCase()) : "NO INSTANCE"
                                                color: profileInstance(modelData.id) ? window.instanceStateColor(profileInstance(modelData.id).state) : textMuted
                                                font.pixelSize: 8
                                                font.bold: true
                                            }
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: profileInstance(modelData.id) ? profileInstance(modelData.id).name + " · " + profileInstance(modelData.id).core : "No Instance assigned"
                                            color: textSecondary
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            visible: !!profileInstance(modelData.id)
                                            text: "SOCKS " + profileInstance(modelData.id).socksPort
                                            color: textMuted
                                            font.family: window.codeFontFamily
                                            font.pixelSize: 9
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            Layout.fillWidth: true
                                            text: profileInstance(modelData.id)
                                                ? (profileInstance(modelData.id).serverProtocol !== "chain" && profileInstance(modelData.id).serverAddress.length
                                                    ? profileInstance(modelData.id).serverAddress + ":" + profileInstance(modelData.id).serverPort
                                                    : profileInstance(modelData.id).server)
                                                : modelData.manualCount + " manual · " + modelData.subscriptionCount + " subscription"
                                            color: textMuted
                                            font.pixelSize: 9
                                            font.family: window.codeFontFamily
                                            elide: Text.ElideMiddle
                                        }
                                        Text {
                                            visible: !!profileInstance(modelData.id)
                                            text: window.formatBytes(Number(profileInstance(modelData.id).uploadedBytes || 0) + Number(profileInstance(modelData.id).downloadedBytes || 0)) + " used"
                                            color: textMuted
                                            font.pixelSize: 9
                                            font.family: window.codeFontFamily
                                        }
                                    }
                                    Text {
                                        visible: !!profileInstance(modelData.id)
                                        text: modelData.manualCount + " manual · " + modelData.subscriptionCount + " subscription"
                                        color: textMuted
                                        font.pixelSize: 8
                                    }
                                }
                            }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: window.cardRadius
                        color: card
                        border.color: line
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 18
                            spacing: 12
                            RowLayout {
                                Layout.fillWidth: true
                                ColumnLayout {
                                    spacing: 3
                                    Text { text: coreDeck.selectedProfileName; color: textPrimary; font.pixelSize: 18; font.bold: true }
                                    Text {
                                        text: {
                                            var p = coreDeck.profiles.find(function(item) { return item.id === coreDeck.selectedProfileId })
                                            var assignedInstance = window.profileInstance(coreDeck.selectedProfileId)
                                            return assignedInstance ? "Instance: " + assignedInstance.name + " · " + assignedInstance.core + " · " + assignedInstance.state : "No Instance is assigned to this Profile"
                                        }
                                        color: textMuted; font.pixelSize: 11
                                    }
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: "Routing & DNS"
                                    enabled: !!window.profileInstance(coreDeck.selectedProfileId)
                                    onClicked: {
                                        var assignedInstance = window.profileInstance(coreDeck.selectedProfileId)
                                        if (assignedInstance) window.openDnsRouting(assignedInstance.id)
                                    }
                                }
                                ToolButton {
                                    id: profileActionsButton
                                    text: "⋯"
                                    onClicked: window.popupContextMenu(profileContextMenu, profileActionsButton, width, height)
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Button {
                                    text: "Manual servers (" + coreDeck.selectedProfileServers.filter(function(s) { return !s.subscription }).length + ")"
                                    flat: true; highlighted: profileTab === "Manual"; onClicked: profileTab = "Manual"
                                }
                                Button {
                                    text: "Subscription (" + coreDeck.selectedProfileServers.filter(function(s) { return s.subscription }).length + ")"
                                    flat: true; highlighted: profileTab === "Subscription"; onClicked: profileTab = "Subscription"
                                }
                                Item { Layout.fillWidth: true }

                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: line }
                            RowLayout {
                                visible: profileTab === "Manual"
                                Layout.fillWidth: true
                                TextField {
                                    Layout.fillWidth: true
                                    placeholderText: "Search name or address…"
                                    text: profileSearchText
                                    onTextChanged: profileSearchText = text
                                }
                                Button { text: "Paste link(s)"; onClicked: coreDeck.pasteServersFromUi() }
                                Button { text: "TCP test"; onClicked: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "tcp") }
                                Button { text: "Real delay"; onClicked: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "real") }
                                Button { text: "Speed test"; onClicked: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "speed") }
                                Button { text: "Remove duplicates"; onClicked: duplicateCleanupDialog.open() }
                                Button { text: "Remove tested invalid"; onClicked: invalidCleanupDialog.open() }
                                Button { text: "+ Add server"; highlighted: true; onClicked: serverEditorDialog.openForCreate() }
                            }
                            RowLayout {
                                visible: profileTab === "Manual"
                                Layout.fillWidth: true
                                Layout.leftMargin: 12
                                Layout.rightMargin: 10
                                spacing: 12
                                Text { text: "SERVER"; color: textMuted; font.pixelSize: 10; font.bold: true; Layout.fillWidth: true }
                                ComboBox {
                                    Layout.preferredWidth: 142
                                    model: ["Manual order", "TCP ping", "Real delay", "Download speed", "Last tested"]
                                    currentIndex: model.indexOf(window.profileServerSortMode)
                                    onActivated: window.profileServerSortMode = currentText
                                }
                                Text { text: "TYPE"; color: textMuted; font.pixelSize: 10; font.bold: true; Layout.preferredWidth: 74 }
                                Text { text: "TRANSPORT · SECURITY"; color: textMuted; font.pixelSize: 10; font.bold: true; Layout.preferredWidth: 130 }
                                Text { text: "CHAIN"; color: textMuted; font.pixelSize: 10; font.bold: true; Layout.preferredWidth: 110 }
                                Text { text: "TEST RESULTS"; color: textMuted; font.pixelSize: 10; font.bold: true; Layout.preferredWidth: 150 }
                                Item { width: 76 }
                            }
                            Rectangle { visible: profileTab === "Manual"; Layout.fillWidth: true; height: 1; color: line }
                            ListView {
                                id: profileServerList
                                visible: profileTab === "Manual"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 1
                                model: window.visibleProfileServers()
                                delegate: Rectangle {
                                    width: profileServerList.width
                                    height: 84
                                    color: modelData.id === coreDeck.selectedInstanceData.serverId ? accentSoft : (serverMouse.containsMouse ? surface2 : "transparent")
                                    border.color: line
                                    MouseArea {
                                        anchors.fill: parent
                                        z: -1
                                        acceptedButtons: Qt.LeftButton
                                        onClicked: {
                                            if (modelData.enabled && coreDeck.selectedInstanceData.profileId === coreDeck.selectedProfileId)
                                                coreDeck.selectServerForInstanceFromUi(coreDeck.selectedInstanceId, modelData.id)
                                        }
                                        onDoubleClicked: {
                                            serverEditorDialog.openForEdit(coreDeck.serverEditorData(coreDeck.selectedProfileId, modelData.id))
                                        }
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 10
                                        spacing: 12
                                        RadioButton {
                                            checked: modelData.id === coreDeck.selectedInstanceData.serverId
                                            enabled: modelData.enabled && coreDeck.selectedInstanceData.profileId === coreDeck.selectedProfileId
                                            onClicked: coreDeck.selectServerForInstanceFromUi(coreDeck.selectedInstanceId, modelData.id)
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3
                                            Text { text: modelData.name; color: textPrimary; font.pixelSize: 12; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: modelData.chain ? (modelData.chainHopCount + " ordered hops") : (modelData.address + ":" + modelData.port); color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 10; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                            Text { text: modelData.protocol + " · " + modelData.transportDetails; color: textSecondary; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                                        }
                                        Rectangle {
                                            radius: 5; color: surface2; border.color: line
                                            Layout.preferredWidth: 74; Layout.preferredHeight: 24
                                            Text { anchors.centerIn: parent; text: modelData.protocol; color: window.protocolAccent(modelData.protocol); font.pixelSize: 9; font.bold: true }
                                        }
                                        Text { text: modelData.transportSecurity; color: textSecondary; font.pixelSize: 10; Layout.preferredWidth: 130 }
                                        Text {
                                            text: modelData.chain
                                                ? (modelData.chainHopCount + " ordered hops")
                                                : (modelData.dialerRoute.length ? "via " + modelData.dialerRoute : "direct")
                                            color: modelData.chain || modelData.dialerRoute.length ? accentText : textMuted
                                            font.pixelSize: 10
                                            Layout.preferredWidth: 110
                                            elide: Text.ElideRight
                                        }
                                        ColumnLayout {
                                            Layout.preferredWidth: 150
                                            spacing: 1
                                            Text { text: "TCP " + modelData.tcpResult; color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 9 }
                                            Text { text: "REAL " + (Number(modelData.realLatencyMs) >= 0 ? modelData.realLatencyMs + " ms" : modelData.realResult); color: Number(modelData.realLatencyMs) >= 0 ? success : textMuted; font.family: window.codeFontFamily; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: "SPEED " + (Number(modelData.downloadMbps) >= 0 ? Number(modelData.downloadMbps).toFixed(2) + " Mbit/s" : modelData.speedResult); color: Number(modelData.downloadMbps) >= 0 ? accentText : textMuted; font.family: window.codeFontFamily; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: modelData.lastTestedLabel; color: textMuted; font.pixelSize: 8 }
                                        }
                                        ToolButton { text: "✎"; Accessible.name: "Edit server"; onClicked: serverEditorDialog.openForEdit(coreDeck.serverEditorData(coreDeck.selectedProfileId, modelData.id)) }
                                        ToolButton { text: modelData.pinned ? "★" : "☆"; onClicked: coreDeck.toggleServerPinnedFromUi(coreDeck.selectedProfileId, modelData.id) }
                                        ToolButton { visible: modelData.pinned; text: "↑"; onClicked: window.movePinnedServer(modelData.id, -1) }
                                        ToolButton { visible: modelData.pinned; text: "↓"; onClicked: window.movePinnedServer(modelData.id, 1) }
                                        ToolButton { id: serverActionsButton; text: "⋯"; onClicked: window.popupContextMenu(serverMenu, serverActionsButton, width, height) }
                                    }
                                    MouseArea {
                                        id: serverMouse
                                        anchors.fill: parent
                                        acceptedButtons: Qt.RightButton
                                        hoverEnabled: true
                                        z: 2
                                        onClicked: function(mouse) {
                                            if (mouse.button === Qt.RightButton)
                                                window.popupContextMenu(serverMenu, serverMouse, mouse.x, mouse.y)
                                        }
                                    }
                                    CoreDeckMenu { popupLayer: windowPopupLayer; menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent;
                                        id: serverMenu
                                        CoreDeckMenuItem { text: "Edit server"; onTriggered: { serverEditorDialog.openForEdit(coreDeck.serverEditorData(coreDeck.selectedProfileId, modelData.id)) } }
                                        CoreDeckSubmenu {
                                            menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent
                                            title: "Test server"
                                            CoreDeckMenuItem { text: "TCP connect"; onTriggered: coreDeck.testServerFromUi(coreDeck.selectedProfileId, modelData.id, "tcp") }
                                            CoreDeckMenuItem { text: "Real HTTP delay"; onTriggered: coreDeck.testServerFromUi(coreDeck.selectedProfileId, modelData.id, "real") }
                                            CoreDeckMenuItem { text: "Download speed"; onTriggered: coreDeck.testServerFromUi(coreDeck.selectedProfileId, modelData.id, "speed") }
                                        }
                                        CoreDeckMenuItem { text: "Duplicate server"; enabled: !modelData.subscription; onTriggered: coreDeck.duplicateServerFromUi(coreDeck.selectedProfileId, modelData.id) }
                                        CoreDeckMenuItem {
                                            text: modelData.enabled ? ((modelData.isChainDependency || modelData.isDialerDependency || modelData.isAssignedToInstance) ? "Disable server (in use)" : "Disable server") : "Enable server"
                                            enabled: !modelData.enabled || (!modelData.isChainDependency && !modelData.isDialerDependency && !modelData.isAssignedToInstance)
                                            onTriggered: coreDeck.toggleServerEnabledFromUi(coreDeck.selectedProfileId, modelData.id)
                                        }
                                        CoreDeckMenuItem { text: modelData.pinned ? "Unpin server" : "Pin server"; onTriggered: coreDeck.toggleServerPinnedFromUi(coreDeck.selectedProfileId, modelData.id) }
                                        CoreDeckSubmenu { menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent;
                                     id: assignServerToInstanceMenu
                                    title: "Assign to Instance"
                                    property string sourceProfileId: coreDeck.selectedProfileId
                                    property string sourceServerId: modelData.id
                                    enabled: modelData.enabled && coreDeck.instances.some(function(instance) { return instance.profileId === assignServerToInstanceMenu.sourceProfileId })
                                    Repeater {
                                        model: coreDeck.instances.filter(function(instance) { return instance.profileId === assignServerToInstanceMenu.sourceProfileId })
                                        delegate: CoreDeckMenuItem {
                                            text: modelData.name
                                            enabled: !modelData.running
                                            onTriggered: coreDeck.assignServerToInstanceFromUi(assignServerToInstanceMenu.sourceProfileId, assignServerToInstanceMenu.sourceServerId, modelData.id)
                                        }
                                    }
                                }
                                        CoreDeckMenuItem {
                                    text: modelData.chain ? "Copy server JSON (use Export Proxy Chain)" : (modelData.hasDialerRoute ? "Copy server JSON (export Profile for route dependencies)" : "Copy server JSON")
                                    enabled: !modelData.chain && !modelData.hasDialerRoute
                                    onTriggered: coreDeck.copyServerToClipboardFromUi(coreDeck.selectedProfileId, modelData.id)
                                }
                                        CoreDeckMenuItem { text: "Move up"; onTriggered: coreDeck.moveServerFromUi(coreDeck.selectedProfileId, modelData.id, -1) }
                                        CoreDeckMenuItem { text: "Move down"; onTriggered: coreDeck.moveServerFromUi(coreDeck.selectedProfileId, modelData.id, 1) }
                                        CoreDeckSubmenu { menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent;
                                             id: moveServerToProfileMenu
                                            title: "Move to profile"
                                            enabled: !modelData.subscription && !modelData.chain && !modelData.hasDialerRoute && !modelData.isChainDependency && !modelData.isDialerDependency && !modelData.isAssignedToInstance
                                            property string sourceProfileId: coreDeck.selectedProfileId
                                            property string sourceServerId: modelData.id
                                            Repeater {
                                                model: coreDeck.profiles.filter(function(profile) { return profile.id !== moveServerToProfileMenu.sourceProfileId })
                                                delegate: CoreDeckMenuItem {
                                                    text: modelData.name
                                                    onTriggered: coreDeck.moveServerToProfileFromUi(moveServerToProfileMenu.sourceProfileId, moveServerToProfileMenu.sourceServerId, modelData.id)
                                                }
                                            }
                                        }
                                        CoreDeckMenuItem { text: "Test latency"; enabled: modelData.enabled && !modelData.chain; onTriggered: coreDeck.testServerFromUi(coreDeck.selectedProfileId, modelData.id) }
                                        CoreDeckMenuSeparator {}
                                        CoreDeckMenuItem { text: "Export proxy chain…"; visible: modelData.chain; onTriggered: window.exportProxyChainArchive(coreDeck.selectedProfileId, modelData.id) }
                                        CoreDeckMenuItem {
                                            text: modelData.isAssignedToInstance ? "Remove server (assigned to an Instance)" : (modelData.isChainDependency ? "Remove server (used by a Proxy Chain)" : (modelData.isDialerDependency ? "Remove server (used as a dial-through Hop)" : "Remove server"))
                                            enabled: !modelData.isChainDependency && !modelData.isDialerDependency && !modelData.isAssignedToInstance
                                            onTriggered: window.confirmDeleteServer(modelData.id)
                                        }
                                    }
                                }
                            }
                            ColumnLayout {
                                visible: profileTab === "Subscription"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                spacing: 10
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "SUBSCRIPTION SOURCES"; color: textMuted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.8 }
                                    Item { Layout.fillWidth: true }
                                    Button { text: "Refresh all"; onClicked: coreDeck.refreshProfileSubscriptionsFromUi() }
                                    Button { text: "+ Add subscription"; highlighted: true; onClicked: window.openSubscriptionEditor("") }
                                }
                                ListView {
                                    visible: coreDeck.selectedProfileSubscriptions.length > 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Math.min(230, contentHeight)
                                    clip: true
                                    spacing: 6
                                    model: coreDeck.selectedProfileSubscriptions
                                    delegate: Rectangle {
                                        width: ListView.view.width
                                        height: 66
                                        radius: 7
                                        color: card
                                        border.color: line
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 3
                                                Text { text: modelData.name; color: textPrimary; font.pixelSize: 12; font.bold: true }
                                                Text { text: modelData.url; color: textMuted; font.pixelSize: 9; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                            }
                                            Text { text: modelData.enabled ? "ENABLED" : "PAUSED"; color: modelData.enabled ? success : textMuted; font.pixelSize: 9; font.bold: true }
                                            ToolButton { text: "↻"; Accessible.name: "Refresh subscription"; onClicked: coreDeck.refreshProfileSubscriptionsFromUi() }
                                            ToolButton { text: "Edit"; onClicked: window.openSubscriptionEditor(modelData.id) }
                                            ToolButton { text: "×"; onClicked: { pendingDeleteSubscriptionId = modelData.id; subscriptionDeleteDialog.open() } }
                                        }
                                    }
                                }
                                Text {
                                    visible: coreDeck.selectedProfileSubscriptions.length === 0
                                    Layout.fillWidth: true
                                    text: "No subscription sources are configured for this Profile."
                                    color: textMuted
                                    font.pixelSize: 11
                                    padding: 12
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "IMPORTED SERVERS"; color: textMuted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.8 }
                                    Item { Layout.fillWidth: true }
                                    Text { text: coreDeck.selectedProfileServers.filter(function(server) { return server.subscription }).length + " servers"; color: textMuted; font.pixelSize: 9 }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 1
                                    model: coreDeck.selectedProfileServers.filter(function(server) { return server.subscription })
                                    delegate: Rectangle {
                                        width: ListView.view.width; height: 70; color: "transparent"; border.color: line
                                        RowLayout {
                                            anchors.fill: parent; anchors.margins: 10
                                            spacing: 9
                                            RadioButton {
                                                checked: modelData.id === coreDeck.selectedInstanceData.serverId
                                                enabled: modelData.enabled && coreDeck.selectedInstanceData.profileId === coreDeck.selectedProfileId
                                                onClicked: coreDeck.selectServerForInstanceFromUi(coreDeck.selectedInstanceId, modelData.id)
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true; spacing: 3
                                                Text { text: modelData.name; color: textPrimary; font.pixelSize: 11; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                                Text { text: modelData.chain ? (modelData.chainHopCount + " ordered hops") : (modelData.address + ":" + modelData.port); color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 9; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                                Text { text: modelData.protocol + " · " + modelData.transportDetails + " · TCP " + modelData.tcpResult + " · REAL " + modelData.realResult + " · SPEED " + modelData.speedResult + " · " + modelData.lastTestedLabel; color: textMuted; font.pixelSize: 8; elide: Text.ElideRight; Layout.fillWidth: true }
                                            }
                                            Text { text: modelData.protocol; color: window.protocolAccent(modelData.protocol); font.pixelSize: 9 }
                                            Text { text: modelData.transportSecurity; color: textMuted; font.pixelSize: 9 }
                                            Text { text: modelData.ping; color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 9 }
                                            ToolButton { text: "Test"; Accessible.name: "Test subscription server"; onClicked: coreDeck.testServerFromUi(coreDeck.selectedProfileId, modelData.id) }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Dialog {
                        id: duplicateCleanupDialog
                        modal: true
                        title: "Remove duplicate servers"
                        standardButtons: Dialog.Yes | Dialog.Cancel
                        Label { text: "Remove exact duplicate connection configurations from this Profile? Servers currently used by an Instance or route will be preserved."; wrapMode: Text.WordWrap }
                        onAccepted: { var removed = coreDeck.removeDuplicateServersFromUi(coreDeck.selectedProfileId); cleanupFeedbackDialog.message = removed + " duplicate server(s) removed. Referenced servers were preserved."; cleanupFeedbackDialog.open() }
                    }
                    Dialog {
                        id: invalidCleanupDialog
                        modal: true
                        title: "Remove tested invalid servers"
                        standardButtons: Dialog.Yes | Dialog.Cancel
                        Label { text: "Remove servers with a definitive failure recorded by the latest Real HTTP test. TCP-only timeouts and untested servers are not removed."; wrapMode: Text.WordWrap }
                        onAccepted: { var removed = coreDeck.removeTestedInvalidServersFromUi(coreDeck.selectedProfileId); cleanupFeedbackDialog.message = removed + " tested invalid server(s) removed. Referenced servers were preserved."; cleanupFeedbackDialog.open() }
                    }
                    Dialog {
                        id: cleanupFeedbackDialog
                        modal: true
                        title: "Cleanup results"
                        property string message: ""
                        standardButtons: Dialog.Ok
                        Label { text: cleanupFeedbackDialog.message; wrapMode: Text.WordWrap }
                    }
                    CoreDeckMenu { popupLayer: windowPopupLayer; menuSurface: card; menuBorder: borderStrong; menuText: textPrimary; menuMuted: textMuted; menuHover: accentSoft; menuAccent: accent;
                        id: profileContextMenu
                        CoreDeckMenuItem { text: "Rename profile"; onTriggered: window.renameProfile(coreDeck.selectedProfileId) }
                        CoreDeckMenuItem { text: "Duplicate profile"; onTriggered: window.duplicateProfile(coreDeck.selectedProfileId) }
                        CoreDeckMenuItem { text: "Import Proxy Chain…"; onTriggered: window.importProxyChainArchive() }
                        CoreDeckMenuItem { text: "Paste servers from clipboard"; onTriggered: coreDeck.pasteServersFromUi() }
                        CoreDeckSubmenu {
                            title: "Test all servers"
                            CoreDeckMenuItem { text: "TCP connect"; onTriggered: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "tcp") }
                            CoreDeckMenuItem { text: "Real HTTP delay"; onTriggered: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "real") }
                            CoreDeckMenuItem { text: "Download speed"; onTriggered: coreDeck.testProfileFromUi(coreDeck.selectedProfileId, "speed") }
                        }
        CoreDeckMenuItem { text: "Export Profile…"; onTriggered: window.exportProfileArchive(coreDeck.selectedProfileId) }
        CoreDeckMenuItem { text: "Import Profile…"; onTriggered: window.importProfileArchive() }
                        CoreDeckMenuSeparator {}
                        CoreDeckMenuItem { text: "Delete profile"; onTriggered: window.confirmDeleteProfile(coreDeck.selectedProfileId) }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 14
                    visible: pageName === "Instances"
                    onVisibleChanged: if (visible) window.loadSelectedInstance()
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 3
                            Text { text: "Instances"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "One Instance = one core process with its own inbound ports, outbound chain and routing Profile."; color: textMuted; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Button { text: "Duplicate"; enabled: coreDeck.selectedInstanceId.length > 0; onClicked: coreDeck.duplicateInstanceFromUi(coreDeck.selectedInstanceId) }
                        Button { text: "+ New instance"; highlighted: true; onClicked: coreDeck.addInstanceFromUi() }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property bool narrowLayout: width < 760
                        columns: narrowLayout ? 1 : 2
                        columnSpacing: 14
                        rowSpacing: 14
                        Rectangle {
                            Layout.preferredWidth: parent.narrowLayout ? parent.width : 396
                            Layout.preferredHeight: parent.narrowLayout ? 260 : -1
                            Layout.fillWidth: parent.narrowLayout
                            Layout.fillHeight: !parent.narrowLayout
                            radius: window.cardRadius
                            color: card
                            border.color: line
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "YOUR INSTANCES"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                    Item { Layout.fillWidth: true }
                                    Text { text: coreDeck.instances.length; color: textMuted; font.pixelSize: 10 }
                                }
                                ListView {
                                    id: instanceList
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 6
                                    model: coreDeck.instances
                                    delegate: Rectangle {
                                        width: instanceList.width
                                        height: 66
                                        radius: 8
                                        color: modelData.id === coreDeck.selectedInstanceId ? (lightTheme ? accentSoft : accentSoft) : "transparent"
                                        border.color: modelData.id === coreDeck.selectedInstanceId ? accent : line
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: { coreDeck.selectInstanceFromUi(modelData.id); window.loadSelectedInstance() }
                                        }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            spacing: 8
                                            Rectangle { width: 8; height: 8; radius: 4; color: modelData.running ? success : textMuted }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 3
                                                Text { text: modelData.name; color: textPrimary; font.pixelSize: 12; font.bold: true }
                                                Text { text: modelData.core + " · " + modelData.server; color: textMuted; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                                            }
                                            Text { text: ":" + modelData.socksPort; color: textMuted; font.family: window.codeFontFamily; font.pixelSize: 10 }
                                        }
                                    }
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 82
                                    radius: 8
                                    color: sunken
                                    border.color: line
                                    border.width: 1
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 5
                                        Text { text: "TIP"; color: textMuted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.7 }
                                        Text { Layout.fillWidth: true; text: "Give each browser its own Instance and port. Point its proxy setting to socks5://127.0.0.1:" + (coreDeck.selectedInstanceData.socksPort || "10808"); color: textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap }
                                    }
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: parent.narrowLayout ? 620 : -1
                            Layout.fillHeight: !parent.narrowLayout
                            radius: window.cardRadius
                            color: card
                            border.color: line
                            visible: coreDeck.selectedInstanceData.id !== undefined
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 14
                                RowLayout {
                                    Layout.fillWidth: true
                                    ColumnLayout {
                                        spacing: 3
                                        Text { text: coreDeck.selectedInstanceData.name || "Instance"; color: textPrimary; font.pixelSize: 18; font.bold: true }
                                        Text { text: coreDeck.selectedInstanceData.core + " · " + coreDeck.selectedInstanceData.state; color: textMuted; font.pixelSize: 10 }
                                    }
                                    Item { Layout.fillWidth: true }
                                    Button { text: "Open JSON"; onClicked: { pageName = "Config Editor"; configEditorSelectedInstance = coreDeck.selectedInstanceId; coreDeck.openPageFromUi(8); coreDeck.openConfigEditorFromUi(configEditorSelectedInstance, "generated"); configEditorText = coreDeck.configEditorJson } }
                                    Button { text: "Restart"; visible: coreDeck.selectedInstanceData.running; onClicked: coreDeck.restartInstanceFromUi(coreDeck.selectedInstanceId) }
                                    Button { text: coreDeck.selectedInstanceData.running ? "Stop" : "Start"; onClicked: coreDeck.selectedInstanceData.running ? coreDeck.stopInstanceFromUi(coreDeck.selectedInstanceId) : coreDeck.startInstanceFromUi(coreDeck.selectedInstanceId) }
                                }
                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    columnSpacing: 16
                                    rowSpacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "INSTANCE NAME"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        TextField { id: instanceNameField; Layout.fillWidth: true; placeholderText: "Instance name"; enabled: true }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "PROFILE (SERVERS + ROUTING)"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        ComboBox { id: profileField; Layout.fillWidth: true; model: coreDeck.profiles; textRole: "name"; valueRole: "id"; displayText: currentIndex >= 0 ? currentText : "No Profile assigned"; enabled: true; onActivated: { coreDeck.selectProfileForInstanceFromUi(currentValue); serverField.currentIndex = -1 } }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.columnSpan: 2
                                        Text { text: "CORE"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        ComboBox { id: coreField; visible: false; model: ["Xray", "sing-box"] }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 10
                                            Button {
                                                Layout.fillWidth: true
                                                highlighted: coreField.currentIndex === 0
                                                onClicked: coreField.currentIndex = 0
                                                contentItem: ColumnLayout {
                                                    spacing: 3
                                                    Label { text: "Xray"; color: textPrimary; font.pixelSize: 13; font.bold: true }
                                                    Label { text: "Ready"; color: success; font.pixelSize: 10 }
                                                }
                                            }
                                            Button {
                                                Layout.fillWidth: true
                                                highlighted: coreField.currentIndex === 1
                                                onClicked: coreField.currentIndex = 1
                                                contentItem: ColumnLayout {
                                                    spacing: 3
                                                    Label { text: "sing-box"; color: textPrimary; font.pixelSize: 13; font.bold: true }
                                                    Label { text: coreDeck.coreExecutables.length > 1 && coreDeck.coreExecutables[1].installed ? "Ready" : "Not installed"; color: coreDeck.coreExecutables.length > 1 && coreDeck.coreExecutables[1].installed ? success : warn; font.pixelSize: 10 }
                                                }
                                            }
                                            Button {
                                                visible: !(coreDeck.coreExecutables.length > 1 && coreDeck.coreExecutables[1].installed)
                                                text: "Install in Core Manager"
                                                onClicked: { pageName = "Core Manager"; coreDeck.openPageFromUi(4) }
                                            }
                                        }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "SOCKS / MIXED PORT"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        TextField { id: socksPortField; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly; enabled: true }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "HTTP PORT"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        TextField { id: httpPortField; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly; enabled: true }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "MAIN SERVER"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        ComboBox {
                                            id: serverField
                                            Layout.fillWidth: true
                                            model: coreDeck.selectedProfileServers.filter(function(server) { return server.enabled })
                                            textRole: "selectorLabel"; valueRole: "id"
                                            displayText: currentIndex >= 0 ? currentText.split(" · ").slice(0, 3).join(" · ") : "No outbound selected"
                                            enabled: profileField.currentIndex >= 0
                                            delegate: ItemDelegate {
                                                width: serverField.width
                                                contentItem: ColumnLayout {
                                                    spacing: 2
                                                    Text { Layout.fillWidth: true; text: modelData.name + " · " + modelData.address + ":" + modelData.port + " · " + modelData.protocol; color: textPrimary; font.pixelSize: 11; elide: Text.ElideRight }
                                                    Text { Layout.fillWidth: true; text: modelData.transportDetails + " · TCP " + modelData.tcpResult + " · REAL " + modelData.realResult + " · SPEED " + modelData.speedResult; color: textMuted; font.pixelSize: 9; elide: Text.ElideRight }
                                                    Text { Layout.fillWidth: true; text: modelData.lastTestedLabel; color: textMuted; font.pixelSize: 8 }
                                                }
                                                highlighted: serverField.highlightedIndex === index
                                                onClicked: { serverField.currentIndex = index; serverField.popup.close() }
                                            }
                                        }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Text { text: "OUTBOUND CHAIN"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                        Text { text: coreDeck.selectedInstanceData.chain || "Direct"; color: textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap }
                                    }
                                    CheckBox { id: autoStartField; text: "Start with CoreDeck"; Layout.columnSpan: 2; enabled: true }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: line }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Button { text: "Delete instance"; onClicked: window.confirmDeleteInstance(coreDeck.selectedInstanceId) }
                                    Item { Layout.fillWidth: true }
                                    Text { text: coreDeck.selectedInstanceData.running ? "Save stores changes; Save & restart applies them to the running core." : "Ports are reserved independently for each Instance."; color: textMuted; font.pixelSize: 10 }
                                    Button {
                                        text: "Save"
                                        enabled: true
                                        onClicked: {
                                            if (coreDeck.saveInstanceSettingsFromUi(coreDeck.selectedInstanceId, instanceNameField.text, profileField.currentValue || "", serverField.currentValue || "", coreField.currentText, Number(socksPortField.text), Number(httpPortField.text), autoStartField.checked, false))
                                                window.loadSelectedInstance()
                                        }
                                    }
                                    Button {
                                        text: "Save & restart"
                                        highlighted: true
                                        onClicked: {
                                            if (coreDeck.saveInstanceSettingsFromUi(coreDeck.selectedInstanceId, instanceNameField.text, profileField.currentValue || "", serverField.currentValue || "", coreField.currentText, Number(socksPortField.text), Number(httpPortField.text), autoStartField.checked, true))
                                                window.loadSelectedInstance()
                                        }
                                    }
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: parent.narrowLayout ? 620 : -1
                            Layout.fillHeight: !parent.narrowLayout
                            visible: coreDeck.selectedInstanceData.id === undefined
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            Text { anchors.centerIn: parent; text: "Select an Instance to edit its settings."; color: textMuted; font.pixelSize: 13 }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 14
                    visible: pageName === "Core Manager"
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 3
                            Text { text: "Core Manager"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "Manage the external core binaries used by your Instances."; color: textMuted; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "Open release pages"
                            onClicked: {
                                Qt.openUrlExternally("https://github.com/XTLS/Xray-core/releases")
                                Qt.openUrlExternally("https://github.com/SagerNet/sing-box/releases")
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: width < 700 ? 1 : 2
                        columnSpacing: 12
                        rowSpacing: 12
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 224
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 16; spacing: 9
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "Xray-core"; color: textPrimary; font.pixelSize: 17; font.bold: true }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: window.coreExecutableInfo("xray").installed ? "READY" : "NOT INSTALLED"
                                        color: window.coreExecutableInfo("xray").installed ? success : warn
                                        font.pixelSize: 9; font.bold: true
                                    }
                                }
                                Text { text: "VLESS · VMess · Trojan · Shadowsocks · Reality"; color: textMuted; font.pixelSize: 11 }
                                Text { text: "BINARY PATH"; color: textMuted; font.pixelSize: 9; font.bold: true; font.letterSpacing: 0.7 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    TextField {
                                        id: xrayCorePath
                                        Layout.fillWidth: true
                                        placeholderText: "Automatic PATH / portable discovery"
                                        text: window.coreExecutableInfo("xray").path || ""
                                    }
                                    Button { text: "Browse"; onClicked: { corePathTarget = "xray"; coreBinaryDialog.open() } }
                                }
                                Text { text: "Used by: " + window.instancesUsingCore("xray"); color: textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Button { text: "View releases"; onClicked: Qt.openUrlExternally("https://github.com/XTLS/Xray-core/releases") }
                                    Item { Layout.fillWidth: true }
                                    Text { text: window.coreExecutableInfo("xray").installed ? "Detected" : "Choose a binary"; color: textMuted; font.pixelSize: 10 }
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 224
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 16; spacing: 9
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "sing-box"; color: textPrimary; font.pixelSize: 17; font.bold: true }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: window.coreExecutableInfo("sing-box").installed ? "READY" : "NOT INSTALLED"
                                        color: window.coreExecutableInfo("sing-box").installed ? success : warn
                                        font.pixelSize: 9; font.bold: true
                                    }
                                }
                                Text { text: "Hysteria2 · TUIC · WireGuard · TUN"; color: textMuted; font.pixelSize: 11 }
                                Text { text: "BINARY PATH"; color: textMuted; font.pixelSize: 9; font.bold: true; font.letterSpacing: 0.7 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    TextField {
                                        id: singBoxCorePath
                                        Layout.fillWidth: true
                                        placeholderText: "Automatic PATH / portable discovery"
                                        text: window.coreExecutableInfo("sing-box").path || ""
                                    }
                                    Button { text: "Browse"; onClicked: { corePathTarget = "sing-box"; coreBinaryDialog.open() } }
                                }
                                Text { text: "Used by: " + window.instancesUsingCore("sing-box"); color: textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Button { text: "View releases"; onClicked: Qt.openUrlExternally("https://github.com/SagerNet/sing-box/releases") }
                                    Item { Layout.fillWidth: true }
                                    Text { text: window.coreExecutableInfo("sing-box").installed ? "Detected" : "Choose a binary"; color: textMuted; font.pixelSize: 10 }
                                }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Button {
                            text: "Save & validate paths"
                            highlighted: true
                            onClicked: coreDeck.saveCorePathsFromUi(xrayCorePath.text, singBoxCorePath.text)
                        }
                        Text {
                            Layout.fillWidth: true
                            text: coreManagerStatus
                            color: coreManagerStatus.toLowerCase().indexOf("passed") >= 0 || coreManagerStatus.toLowerCase().indexOf("saved") >= 0 ? success : textMuted
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        color: card; border.color: line; radius: 10
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 14; spacing: 5
                            Text { text: "MANUAL UPDATE POLICY"; color: textMuted; font.pixelSize: 9; font.bold: true; font.letterSpacing: 0.8 }
                            Text {
                                Layout.fillWidth: true
                                text: "CoreDeck intentionally does not bundle, download or silently replace core binaries. Install updates yourself, then select or validate the executable above. GeoIP / GeoSite files remain at the paths referenced by each core configuration."
                                color: textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 12
                    visible: pageName === "Traffic Monitor"
                    onVisibleChanged: if (visible) { trafficChart.requestPaint(); window.refreshLiveConnections() }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 3
                            Text { text: "Traffic Monitor"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "Live rates, route tags and recent connection records from core access logs."; color: textMuted; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "Reset counters"
                            onClicked: {
                                coreDeck.resetTrafficCountersFromUi()
                                window.bandwidthHistory = []
                                window.lastTrafficSampleAt = 0
                                bandwidthChart.requestPaint()
                                trafficChart.requestPaint()
                            }
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        spacing: 6
                        Button {
                            text: "All instances"
                            highlighted: trafficSelectedInstanceId.length === 0
                            onClicked: { trafficSelectedInstanceId = ""; trafficChart.requestPaint(); window.refreshLiveConnections() }
                        }
                        Repeater {
                            model: coreDeck.instances
                            delegate: Button {
                                text: modelData.name
                                highlighted: trafficSelectedInstanceId === modelData.id
                                onClicked: { trafficSelectedInstanceId = modelData.id; trafficChart.requestPaint(); window.refreshLiveConnections() }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "RANGE"; color: textMuted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.8 }
                        Item { Layout.fillWidth: true }
                        Button { text: "1m"; highlighted: trafficRange === "1m"; onClicked: { trafficRange = "1m"; trafficChart.requestPaint() } }
                        Button { text: "15m"; highlighted: trafficRange === "15m"; onClicked: { trafficRange = "15m"; trafficChart.requestPaint() } }
                        Button { text: "1h"; highlighted: trafficRange === "1h"; onClicked: { trafficRange = "1h"; trafficChart.requestPaint() } }
                        Button { text: "24h"; highlighted: trafficRange === "24h"; onClicked: { trafficRange = "24h"; trafficChart.requestPaint() } }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: width < 760 ? 2 : 4
                        columnSpacing: 10
                        rowSpacing: 10
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 86
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 14; spacing: 6
                                Text { text: "DOWNLOAD NOW"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                Text { text: window.formatBytes(window.trafficCurrentRate("downloadRate")) + "/s"; color: accentText; font.pixelSize: 21; font.bold: true; font.family: window.codeFontFamily }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 86
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 14; spacing: 6
                                Text { text: "UPLOAD NOW"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                Text { text: window.formatBytes(window.trafficCurrentRate("uploadRate")) + "/s"; color: amber; font.pixelSize: 21; font.bold: true; font.family: window.codeFontFamily }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 86
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 14; spacing: 6
                                Text { text: "SESSION TOTAL"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                Text { text: window.formatBytes(window.trafficTotalBytes()); color: textPrimary; font.pixelSize: 21; font.bold: true; font.family: window.codeFontFamily }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 86
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 14; spacing: 6
                                Text { text: "RECENT CONNECTIONS"; color: textMuted; font.pixelSize: 10; font.bold: true }
                                Text { text: String(window.liveConnections.length); color: success; font.pixelSize: 21; font.bold: true; font.family: window.codeFontFamily }
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(190, Math.min(260, window.height * 0.29))
                        color: card; border.color: line; radius: 10
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 12; spacing: 6
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "THROUGHPUT"; color: textPrimary; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.7 }
                                Item { Layout.fillWidth: true }
                                Text { text: "↓ Download"; color: accent; font.pixelSize: 10 }
                                Text { text: "↑ Upload"; color: amber; font.pixelSize: 10 }
                            }
                            Canvas {
                                id: trafficChart
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)
                                    if (width < 2 || height < 2) return
                                    ctx.lineWidth = 1
                                    ctx.strokeStyle = line
                                    for (var grid = 1; grid <= 4; ++grid) {
                                        var gy = grid * height / 5
                                        ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(width, gy); ctx.stroke()
                                    }
                                    var source = window.bandwidthHistory
                                    var selected = source.slice(Math.max(0, source.length - window.trafficRangeLimit()))
                                    if (selected.length < 2) return
                                    var stride = Math.max(1, Math.ceil(selected.length / 300))
                                    var samples = []
                                    for (var i = 0; i < selected.length; i += stride) samples.push(selected[i])
                                    if (samples[samples.length - 1] !== selected[selected.length - 1]) samples.push(selected[selected.length - 1])
                                    var maxRate = 1
                                    for (var n = 0; n < samples.length; ++n)
                                        maxRate = Math.max(maxRate, window.trafficSampleRate(samples[n], "up"), window.trafficSampleRate(samples[n], "down"))
                                    ctx.fillStyle = textMuted
                                    ctx.font = "10px sans-serif"
                                    ctx.fillText(window.formatBytes(maxRate * 1024) + "/s", 4, 12)
                                    function drawSeries(key, color) {
                                        ctx.beginPath(); ctx.strokeStyle = color; ctx.lineWidth = 2
                                        for (var n = 0; n < samples.length; ++n) {
                                            var value = window.trafficSampleRate(samples[n], key)
                                            var px = n * width / (samples.length - 1)
                                            var py = height - (value / maxRate) * (height - 18) - 4
                                            if (n === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py)
                                        }
                                        ctx.stroke()
                                    }
                                    drawSeries("down", accent)
                                    drawSeries("up", amber)
                                }
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        property bool narrowLayout: width < 900
                        Layout.preferredHeight: narrowLayout ? 470 : Math.max(150, Math.min(230, window.height * 0.26))
                        columns: narrowLayout ? 1 : 2
                        columnSpacing: 10
                        rowSpacing: 10
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: parent.narrowLayout ? parent.width : 1
                            Layout.preferredHeight: parent.narrowLayout ? 170 : -1
                            Layout.fillHeight: !parent.narrowLayout
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 12; spacing: 8
                                Text { text: "BY OUTBOUND TAG"; color: textPrimary; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.7 }
                                Repeater {
                                    model: window.trafficOutboundTags()
                                    delegate: ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 4
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text { text: modelData.tag; color: textPrimary; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Text { text: modelData.count + " recent"; color: textMuted; font.pixelSize: 10; font.family: window.codeFontFamily }
                                        }
                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 5
                                            radius: 3
                                            color: line
                                            Rectangle {
                                                width: parent.width * modelData.ratio
                                                height: parent.height
                                                radius: 3
                                                color: modelData.tag.toLowerCase().indexOf("direct") >= 0 ? success : accent
                                            }
                                        }
                                    }
                                }
                                Text { visible: window.trafficOutboundTags().length === 0; text: "No route tags in recent access logs."; color: textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: parent.narrowLayout ? parent.width : 2
                            Layout.preferredHeight: parent.narrowLayout ? 280 : -1
                            Layout.fillHeight: !parent.narrowLayout
                            color: card; border.color: line; radius: 10
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 12; spacing: 6
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "RECENT CONNECTIONS"; color: textPrimary; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.7 }
                                    Item { Layout.fillWidth: true }
                                    Text { text: "access log · refresh 2 s"; color: textMuted; font.pixelSize: 9 }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text { text: "HOST"; color: textMuted; font.pixelSize: 9; Layout.fillWidth: true }
                                    Text { text: "INSTANCE"; color: textMuted; font.pixelSize: 9; Layout.preferredWidth: 78 }
                                    Text { text: "ROUTE"; color: textMuted; font.pixelSize: 9; Layout.preferredWidth: 72 }
                                    Text { text: "RULE"; color: textMuted; font.pixelSize: 9; Layout.preferredWidth: 70 }
                                    Text { text: "↓"; color: textMuted; font.pixelSize: 9; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
                                    Text { text: "↑"; color: textMuted; font.pixelSize: 9; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 2
                                    model: window.liveConnections
                                    ScrollBar.vertical: ScrollBar {}
                                    delegate: RowLayout {
                                        width: ListView.view.width
                                        height: 24
                                        spacing: 6
                                        Text { text: modelData.host; color: textPrimary; font.pixelSize: 10; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Text { text: modelData.instance; color: textMuted; font.pixelSize: 10; Layout.preferredWidth: 78; elide: Text.ElideRight }
                                        Text { text: modelData.route; color: modelData.route.toLowerCase().indexOf("direct") >= 0 ? success : accentText; font.pixelSize: 10; Layout.preferredWidth: 72; elide: Text.ElideRight }
                                        Text { text: modelData.rule; color: textMuted; font.pixelSize: 10; Layout.preferredWidth: 70; elide: Text.ElideRight }
                                        Text { text: modelData.download; color: textMuted; font.pixelSize: 10; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
                                        Text { text: modelData.upload; color: textMuted; font.pixelSize: 10; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
                                    }
                                }
                                Text {
                                    visible: window.liveConnections.length === 0
                                    Layout.fillWidth: true
                                    text: "No recent access-log connections. Enable access logging in the core configuration. Byte totals are not included in access-log records."
                                    color: textMuted; font.pixelSize: 10; wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 12
                    visible: pageName === "Logs"
                    onVisibleChanged: if (visible) window.refreshLogView()
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 3
                            Text { text: "Logs"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "Core output, access log and CoreDeck events, per Instance."; color: textMuted; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Button { text: logsPaused ? "Resume" : "Pause"; onClicked: logsPaused = !logsPaused }
                        Button { text: "Clear"; onClicked: { logsRawText = ""; logsDisplayText = ""; logsStatus = "" } }
                        Button { text: "Export .log"; highlighted: true; onClicked: logsExportDialog.open() }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Button { text: "Core output"; highlighted: logsActiveTab === "Core output"; onClicked: { logsActiveTab = "Core output"; window.refreshLogView() } }
                        Button { text: "Access log"; highlighted: logsActiveTab === "Access log"; onClicked: { logsActiveTab = "Access log"; window.refreshLogView() } }
                        Button { text: "CoreDeck events"; highlighted: logsActiveTab === "CoreDeck events"; onClicked: { logsActiveTab = "CoreDeck events"; window.refreshLogView() } }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: "Filter text or regex…"
                            text: logsFilterText
                            onTextChanged: { logsFilterText = text; window.applyLogFilters() }
                        }
                        ComboBox {
                            id: logsInstanceSelector
                            Layout.preferredWidth: 170
                            enabled: logsActiveTab !== "CoreDeck events"
                            model: [{ id: "", name: "All instances" }].concat(coreDeck.instances.map(function(instance) {
                                return { id: instance.id, name: instance.name }
                            }))
                            textRole: "name"
                            valueRole: "id"
                            currentIndex: logsSelectedInstanceId.length === 0 ? 0 : coreDeck.instances.findIndex(function(instance) {
                                return instance.id === logsSelectedInstanceId
                            }) + 1
                            onActivated: { logsSelectedInstanceId = currentValue; window.refreshLogView() }
                        }
                        CheckBox { text: "Debug"; checked: logsDebugEnabled; onToggled: { logsDebugEnabled = checked; window.applyLogFilters() } }
                        CheckBox { text: "Info"; checked: logsInfoEnabled; onToggled: { logsInfoEnabled = checked; window.applyLogFilters() } }
                        CheckBox { text: "Warning"; checked: logsWarnEnabled; onToggled: { logsWarnEnabled = checked; window.applyLogFilters() } }
                        CheckBox { text: "Error"; checked: logsErrorEnabled; onToggled: { logsErrorEnabled = checked; window.applyLogFilters() } }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: card
                        border.color: line
                        radius: 10
                        clip: true
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            TextArea {
                                id: logsOutput
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                readOnly: true
                                selectByMouse: true
                                wrapMode: TextEdit.NoWrap
                                text: logsDisplayText
                                color: textPrimary
                                font.family: window.codeFontFamily
                                font.pixelSize: 11
                                background: Rectangle { color: sunken; radius: 6 }
                                onTextChanged: if (logsFollowTail) cursorPosition = length
                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: line }
                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: (logsDisplayText.length ? logsDisplayText.split("\n").length : 0) + " lines shown · buffer 5,000 lines"
                                    color: textMuted
                                    font.family: window.codeFontFamily
                                    font.pixelSize: 10
                                }
                                Item { Layout.fillWidth: true }
                                Text { visible: logsStatus.length > 0; text: logsStatus; color: warn; font.pixelSize: 10 }
                                Text { text: logsPaused ? "Ⅱ paused" : "● following tail"; color: logsPaused ? warn : success; font.family: window.codeFontFamily; font.pixelSize: 10 }
                            }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 28
                    anchors.rightMargin: 28
                    anchors.topMargin: 28
                    anchors.bottomMargin: 28
                    spacing: 16
                    visible: pageName === "Config Editor"
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 4
                            Text { text: "Config Editor"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "See the exact JSON each core receives. Switch to raw override to hand-edit it."; color: textMuted; font.pixelSize: 13 }
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "Generated from form"
                            highlighted: window.configEditorSelectedMode !== "raw"
                            onClicked: {
                                coreDeck.openConfigEditorFromUi(window.configEditorSelectedInstance, "generated")
                                window.configEditorSelectedMode = coreDeck.configEditorMode
                                window.configEditorText = coreDeck.configEditorJson
                            }
                        }
                        Button {
                            text: "Raw override"
                            highlighted: window.configEditorSelectedMode === "raw"
                            onClicked: {
                                coreDeck.openConfigEditorFromUi(window.configEditorSelectedInstance, "raw")
                                window.configEditorSelectedMode = coreDeck.configEditorMode
                                window.configEditorText = coreDeck.configEditorJson
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property int layoutColumns: width < 760 ? 1 : (width < 1100 ? 2 : 3)
                        columns: layoutColumns
                        columnSpacing: 14
                        rowSpacing: 14
                        Rectangle {
                            Layout.preferredWidth: parent.layoutColumns === 3 ? 248 : parent.width
                            Layout.preferredHeight: parent.layoutColumns === 3 ? -1 : 180
                            Layout.fillWidth: parent.layoutColumns !== 3
                            Layout.fillHeight: parent.layoutColumns === 3
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 10
                                Text { text: "INSTANCE CONFIGS"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Repeater {
                                    model: coreDeck.instances
                                    delegate: Button {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 54
                                        highlighted: modelData.id === window.configEditorSelectedInstance
                                        onClicked: {
                                            window.configEditorSelectedInstance = modelData.id
                                            coreDeck.openConfigEditorFromUi(modelData.id, window.configEditorSelectedMode)
                                            window.configEditorSelectedMode = coreDeck.configEditorMode
                                            window.configEditorText = coreDeck.configEditorJson
                                        }
                                        contentItem: ColumnLayout {
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 2
                                            Text { text: modelData.name; color: textPrimary; font.pixelSize: 12; font.bold: true }
                                            Text { text: modelData.core + " · " + modelData.state; color: textMuted; font.pixelSize: 10 }
                                        }
                                        background: Rectangle { radius: 8; color: highlighted ? (lightTheme ? accentSoft : accentSoft) : "transparent"; border.color: highlighted ? accent : line }
                                    }
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: parent.layoutColumns === 3 ? -1 : parent.width
                            Layout.preferredHeight: parent.layoutColumns === 3 ? -1 : 520
                            Layout.columnSpan: parent.layoutColumns === 2 ? 2 : 1
                            Layout.fillHeight: parent.layoutColumns === 3
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            clip: true
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 0
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 48
                                    Layout.leftMargin: 14
                                    Layout.rightMargin: 10
                                    Text { text: "config.json"; color: textPrimary; font.family: window.codeFontFamily; font.pixelSize: 12 }
                                    Rectangle { radius: 5; color: panel; border.color: line; height: 22; width: 116
                                        Text { anchors.centerIn: parent; text: window.configEditorSelectedMode === "raw" ? "RAW OVERRIDE" : "GENERATED · READ-ONLY"; color: textMuted; font.pixelSize: 8; font.bold: true }
                                    }
                                    Item { Layout.fillWidth: true }
                                    Button { text: "Format"; enabled: window.configEditorSelectedMode === "raw"; onClicked: { coreDeck.setConfigEditorTextFromUi(window.configEditorText); coreDeck.formatConfigEditorFromUi(); window.configEditorText = coreDeck.configEditorJson } }
                                    Button { text: "Copy"; onClicked: coreDeck.copyConfigEditorFromUi(window.configEditorText) }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: line }
                                TextArea {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Layout.margins: 12
                                    text: window.configEditorText
                                    onTextChanged: { if (window.configEditorText !== text) window.configEditorText = text }
                                    readOnly: window.configEditorSelectedMode !== "raw"
                                    selectByMouse: true
                                    wrapMode: TextEdit.NoWrap
                                    color: textPrimary
                                    selectedTextColor: onAccent
                                    selectionColor: accent
                                    font.family: window.codeFontFamily
                                    font.pixelSize: 12
                                    background: Rectangle { color: "transparent" }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: line }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 32
                                    Layout.leftMargin: 14
                                    Layout.rightMargin: 14
                                    Text { text: window.configEditorText.split("\n").length + " lines  ·  UTF-8  ·  JSON"; color: textMuted; font.pixelSize: 10; font.family: window.codeFontFamily }
                                    Item { Layout.fillWidth: true }
                                    Text { text: window.configEditorSelectedMode === "raw" ? "RAW EDIT MODE" : "GENERATED · READ-ONLY"; color: window.configEditorSelectedMode === "raw" ? amber : success; font.pixelSize: 10; font.bold: true }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.preferredWidth: parent.layoutColumns === 3 ? 260 : parent.width
                            Layout.preferredHeight: parent.layoutColumns === 3 ? -1 : 220
                            Layout.columnSpan: parent.layoutColumns === 2 ? 2 : 1
                            Layout.fillWidth: parent.layoutColumns !== 3
                            Layout.fillHeight: parent.layoutColumns === 3
                            spacing: 12
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                color: card
                                border.color: line
                                radius: window.cardRadius
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 10
                                    Text { text: "VALIDATION"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                    Text { Layout.fillWidth: true; Layout.fillHeight: true; text: coreDeck.configEditorStatus; color: textMuted; font.pixelSize: 12; wrapMode: Text.WordWrap }
                                    Button { text: "Discard override"; visible: window.configEditorSelectedMode === "raw"; Layout.fillWidth: true; onClicked: { coreDeck.discardConfigOverrideFromUi(); window.configEditorSelectedMode = coreDeck.configEditorMode; window.configEditorText = coreDeck.configEditorJson } }
                                }
                            }
                            Button { text: "Export .json"; Layout.fillWidth: true; onClicked: { coreDeck.setConfigEditorTextFromUi(window.configEditorText); coreDeck.exportConfigEditorFromUi() } }
                            Button { text: "Save & restart instance"; highlighted: true; enabled: window.configEditorSelectedMode === "raw"; Layout.fillWidth: true; onClicked: { coreDeck.setConfigEditorTextFromUi(window.configEditorText); coreDeck.saveConfigEditorFromUi(true) } }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 28
                    anchors.rightMargin: 28
                    anchors.topMargin: 28
                    anchors.bottomMargin: 28
                    spacing: 16
                    visible: pageName === "Appearance"
                    onVisibleChanged: if (visible) { pendingTheme = coreDeck.currentTheme; pendingAccent = coreDeck.currentAccent }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 4
                            Text { text: "Appearance"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "Preview your theme and accent here. Apply saves your choice across CoreDeck."; color: textMuted; font.pixelSize: 13 }
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "Apply"
                            highlighted: true
                            enabled: pendingTheme !== coreDeck.currentTheme || pendingAccent !== coreDeck.currentAccent
                            onClicked: {
                                if (pendingTheme !== coreDeck.currentTheme)
                                    coreDeck.setThemeFromUi(pendingTheme)
                                if (pendingAccent !== coreDeck.currentAccent)
                                    coreDeck.setAccentFromUi(pendingAccent)
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property bool narrowLayout: width < 760
                        columns: narrowLayout ? 1 : 2
                        columnSpacing: 20
                        rowSpacing: 16
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: !parent.narrowLayout
                            Layout.preferredHeight: parent.narrowLayout ? 480 : -1
                            Layout.preferredWidth: 1
                            spacing: 14
                            Text { text: "THEME"; color: textMuted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: width > 620 ? 3 : 2
                                columnSpacing: 10
                                rowSpacing: 10
                                Repeater {
                                    model: [
                                        {name:"Graphite",value:"graphite",bg:"#0B0E13",surface:"#12161D"},
                                        {name:"Midnight Navy",value:"midnight-navy",bg:"#0F1A2B",surface:"#18263F"},
                                        {name:"OLED Black",value:"oled-black",bg:"#000000",surface:"#0D0D0F"},
                                        {name:"Paper Light",value:"paper-light",bg:"#F4F6F9",surface:"#FFFFFF"},
                                        {name:"Sand Light",value:"sand-light",bg:"#F5F1EA",surface:"#FFFDF9"}
                                    ]
                                    delegate: Button {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 100
                                        highlighted: pendingTheme === modelData.value || (modelData.value === "paper-light" && pendingTheme === "light")
                                        onClicked: pendingTheme = modelData.value
                                        contentItem: ColumnLayout {
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 6
                                            Rectangle {
                                                Layout.fillWidth: true
                                                Layout.fillHeight: true
                                                radius: 7
                                                color: modelData.bg
                                                border.color: line
                                                Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 8; height: 7; radius: 3; color: window.previewAccentFor(window.pendingAccent) }
                                                Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 8; height: 20; radius: 4; color: modelData.surface }
                                            }
                                            Text { text: modelData.name; color: textPrimary; font.pixelSize: 12; font.bold: true }
                                        }
                                    }
                                }
                            }
                            CheckBox {
                                text: "Follow system light/dark setting"
                                checked: pendingTheme === "system"
                                onToggled: pendingTheme = checked ? "system" : (coreDeck.systemPrefersLight ? "paper-light" : "graphite")
                            }
                            Text { text: "ACCENT"; color: textMuted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                            RowLayout {
                                spacing: 12
                                Repeater {
                                    model: [
                                        {name:"blue",color:window.previewAccentFor("blue")},
                                        {name:"teal",color:window.previewAccentFor("teal")},
                                        {name:"violet",color:window.previewAccentFor("violet")},
                                        {name:"amber",color:window.previewAccentFor("amber")},
                                        {name:"rose",color:window.previewAccentFor("rose")}
                                    ]
                                    delegate: Button {
                                        Layout.preferredWidth: 42
                                        Layout.preferredHeight: 42
                                        onClicked: pendingAccent = modelData.name
                                        background: Rectangle { radius: width / 2; color: modelData.color; border.width: pendingAccent === modelData.name ? 3 : 1; border.color: pendingAccent === modelData.name ? textPrimary : line }
                                    }
                                }
                            }
                            Text { text: "The active accent updates controls, selection states and focus indicators."; color: textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap }
                            Text { text: "DENSITY"; color: textMuted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                            ComboBox {
                                Layout.fillWidth: true
                                model: ["Compact", "Comfortable", "Spacious"]
                                currentIndex: coreDeck.appSettings.density === "compact" ? 0 : (coreDeck.appSettings.density === "spacious" ? 2 : 1)
                                onActivated: coreDeck.setAppearancePreferenceFromUi("density", currentText.toLowerCase())
                            }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 8
                                Text { text: "UI FONT"; color: textMuted; font.pixelSize: 11; font.bold: true }
                                Text { text: "CODE FONT"; color: textMuted; font.pixelSize: 11; font.bold: true }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["System", "Inter", "Vazirmatn"]
                                    currentIndex: coreDeck.appSettings.uiFont === "Inter" ? 1 : (coreDeck.appSettings.uiFont === "Vazirmatn" ? 2 : 0)
                                    onActivated: coreDeck.setAppearancePreferenceFromUi("uiFont", currentText === "System" ? "system" : currentText)
                                }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["JetBrains Mono", "Monospace"]
                                    currentIndex: coreDeck.appSettings.codeFont === "Monospace" ? 1 : 0
                                    onActivated: coreDeck.setAppearancePreferenceFromUi("codeFont", currentText)
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "CORNER RADIUS"; color: textMuted; font.pixelSize: 11; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text { text: coreDeck.appSettings.cornerRadius + " px"; color: textSecondary; font.family: window.codeFontFamily; font.pixelSize: 10 }
                            }
                            Slider {
                                Layout.fillWidth: true
                                from: 0
                                to: 20
                                stepSize: 1
                                value: coreDeck.appSettings.cornerRadius
                                onMoved: coreDeck.setAppearancePreferenceFromUi("cornerRadius", Math.round(value))
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "UI SCALE"; color: textMuted; font.pixelSize: 11; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Text { text: coreDeck.appSettings.uiScale + "%"; color: textSecondary; font.family: window.codeFontFamily; font.pixelSize: 10 }
                            }
                            Slider {
                                Layout.fillWidth: true
                                from: 80
                                to: 140
                                stepSize: 5
                                value: coreDeck.appSettings.uiScale
                                onMoved: coreDeck.setAppearancePreferenceFromUi("uiScale", Math.round(value / 5) * 5)
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: !parent.narrowLayout
                            Layout.preferredHeight: parent.narrowLayout ? 560 : -1
                            Layout.preferredWidth: 1
                            spacing: 12
                            Text { text: "LIVE PREVIEW"; color: pendingPalette.muted; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 270
                                color: pendingPalette.panel
                                border.color: pendingPalette.border
                                radius: window.cardRadius
                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 0
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 48
                                        Layout.leftMargin: 14
                                        Layout.rightMargin: 14
                                        Rectangle { width: 26; height: 26; radius: 7; color: window.previewAccentFor(pendingAccent); Text { anchors.centerIn: parent; text: "◇"; color: window.previewOnAccent(); font.bold: true } }
                                        Text { text: "CoreDeck"; color: pendingPalette.text; font.pixelSize: 14; font.bold: true }
                                        Item { Layout.fillWidth: true }
                                        Text { text: coreDeck.instances.filter(function(i) { return i.running }).length + " / " + coreDeck.instances.length + " running"; color: pendingPalette.muted; font.pixelSize: 10 }
                                    }
                                    Rectangle { Layout.fillWidth: true; height: 1; color: pendingPalette.border }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        spacing: 0
                                        Rectangle {
                                            Layout.preferredWidth: 118
                                            Layout.fillHeight: true
                                            color: pendingPalette.panel
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.margins: 8
                                                Text { text: "Dashboard"; color: window.previewAccentText(); font.pixelSize: 11; font.bold: true }
                                                Text { text: "Instances"; color: pendingPalette.muted; font.pixelSize: 10 }
                                                Text { text: "Profiles"; color: pendingPalette.muted; font.pixelSize: 10 }
                                                Text { text: "Logs"; color: pendingPalette.muted; font.pixelSize: 10 }
                                            }
                                        }
                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            color: pendingPalette.background
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.margins: 12
                                                spacing: 8
                                                RowLayout { Text { text: coreDeck.selectedInstanceData.name || "Brave"; color: pendingPalette.text; font.pixelSize: 14; font.bold: true } Item { Layout.fillWidth: true } Text { text: "RUNNING"; color: pendingPalette.success; font.pixelSize: 9; font.bold: true } }
                                                Text { text: coreDeck.selectedInstanceData.server || "DE-Frankfurt · VLESS Reality"; color: pendingPalette.muted; font.pixelSize: 10 }
                                                Rectangle { Layout.fillWidth: true; height: 2; color: window.previewAccentFor(pendingAccent) }
                                                RowLayout {
                                                    Rectangle {
                                                        width: 52; height: 25; radius: 6
                                                        color: window.previewAccentFor(pendingAccent)
                                                        Text { anchors.centerIn: parent; text: "Start"; color: window.previewOnAccent(); font.pixelSize: 10; font.bold: true }
                                                    }
                                                    Rectangle {
                                                        width: 62; height: 25; radius: 6
                                                        color: pendingPalette.surface
                                                        border.color: pendingPalette.border
                                                        Text { anchors.centerIn: parent; text: "Restart"; color: pendingPalette.text; font.pixelSize: 10 }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                color: pendingPalette.surface
                                border.color: pendingPalette.border
                                radius: window.cardRadius
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 8
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: "THEME TOKENS"; color: pendingPalette.muted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                        Item { Layout.fillWidth: true }
                                        Button { text: "Export .json"; onClicked: { themeStatus = ""; themeExportFileDialog.open() } }
                                        Button { text: "Import theme…"; onClicked: { themeStatus = ""; themeImportFileDialog.open() } }
                                    }
                                    Text {
                                        visible: themeStatus.length > 0
                                        text: themeStatus
                                        color: themeStatus.indexOf("Could not") === 0 || themeStatus.indexOf("Invalid") === 0 ? danger : success
                                        font.pixelSize: 10
                                    }
                                    TextArea {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        readOnly: true
                                        wrapMode: TextEdit.NoWrap
                                        color: pendingPalette.muted
                                        font.family: window.codeFontFamily
                                        font.pixelSize: 10
                                        text: window.themeTokensJson()
                                        background: Rectangle { color: "transparent" }
                                    }
                                }
                            }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 28
                    anchors.rightMargin: 28
                    anchors.topMargin: 28
                    anchors.bottomMargin: 28
                    spacing: 16
                    visible: pageName === "Settings"
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 4
                            Text { text: "Settings"; color: textPrimary; font.pixelSize: 26; font.bold: true }
                            Text { text: "App-wide behaviour. Per-instance options live on the Instances page."; color: textMuted; font.pixelSize: 13 }
                        }
                        Item { Layout.fillWidth: true }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property bool narrowLayout: width < 760
                        columns: narrowLayout ? 1 : 2
                        columnSpacing: 16
                        rowSpacing: 14
                        Rectangle {
                            Layout.preferredWidth: parent.narrowLayout ? parent.width : 210
                            Layout.preferredHeight: parent.narrowLayout ? 250 : -1
                            Layout.fillWidth: parent.narrowLayout
                            Layout.fillHeight: !parent.narrowLayout
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 6
                                Text { text: "SETTINGS"; color: textMuted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.9; leftPadding: 8; bottomPadding: 6 }
                                Button { Layout.fillWidth: true; text: "General"; highlighted: settingsSection === "General"; onClicked: settingsSection = "General" }
                                Button { Layout.fillWidth: true; text: "System Proxy & TUN"; highlighted: settingsSection === "System Proxy & TUN"; onClicked: settingsSection = "System Proxy & TUN" }
                                Button { Layout.fillWidth: true; text: "Ports & Instances"; highlighted: settingsSection === "Ports & Instances"; onClicked: settingsSection = "Ports & Instances" }
                                Button { Layout.fillWidth: true; text: "Updates"; highlighted: settingsSection === "Updates"; onClicked: settingsSection = "Updates" }
                                Button { Layout.fillWidth: true; text: "Backup & Data"; highlighted: settingsSection === "Backup & Data"; onClicked: settingsSection = "Backup & Data" }
                                Button { Layout.fillWidth: true; text: "Advanced"; highlighted: settingsSection === "Advanced"; onClicked: settingsSection = "Advanced" }
                                Button {
                                    Layout.fillWidth: true
                                    text: "Appearance →"
                                    onClicked: { pageName = "Appearance"; coreDeck.openPageFromUi(9) }
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: parent.narrowLayout ? 560 : -1
                            Layout.fillHeight: !parent.narrowLayout
                            clip: true
                            ColumnLayout {
                                width: parent.width
                                spacing: 14
                                Rectangle {
                                    visible: settingsSection === "System Proxy & TUN"
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 176
                                    color: card; border.color: line; radius: window.cardRadius
                                    ColumnLayout {
                                        anchors.fill: parent; anchors.margins: 16; spacing: 10
                                        Text { text: "SYSTEM PROXY & TUN"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                        Text { text: "System-wide proxy and TUN control are not exposed by this build. CoreDeck keeps proxy listeners isolated per Instance instead of changing desktop networking behind your back."; color: textPrimary; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        Item { Layout.fillHeight: true }
                                        Button { text: "Open Instances"; highlighted: true; onClicked: { pageName = "Instances"; coreDeck.openPageFromUi(1) } }
                                    }
                                }
                                Rectangle {
                                    visible: settingsSection === "Ports & Instances"
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 176
                                    color: card; border.color: line; radius: window.cardRadius
                                    ColumnLayout {
                                        anchors.fill: parent; anchors.margins: 16; spacing: 10
                                        Text { text: "PORTS & INSTANCES"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                        Text { text: "Each Instance owns its local SOCKS / HTTP listener ports and lifecycle settings. Configure the port and core for an Instance from its settings panel."; color: textPrimary; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        Item { Layout.fillHeight: true }
                                        Button { text: "Manage Instances"; highlighted: true; onClicked: { pageName = "Instances"; coreDeck.openPageFromUi(1) } }
                                    }
                                }
                        Rectangle {
                            visible: settingsSection === "General"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "GENERAL"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                CheckBox { text: "Ask before stopping all Instances"; checked: coreDeck.appSettings.confirmStopAll; onToggled: coreDeck.setGeneralPreferenceFromUi("confirmStopAll", checked) }
                                CheckBox { text: "Confirm destructive actions"; checked: coreDeck.appSettings.confirmDestructive; onToggled: coreDeck.setGeneralPreferenceFromUi("confirmDestructive", checked) }
                            }
                        }
                        Rectangle {
                            visible: settingsSection === "Advanced"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "NETWORK & ROUTING"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Text { text: "DNS servers, routing rules and outbound policy are configured per Instance."; color: textPrimary; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Item { Layout.fillHeight: true }
                                Button { text: "Open DNS & Routing…"; highlighted: true; onClicked: window.openDnsRouting(coreDeck.selectedInstanceId) }
                            }
                        }
                        Rectangle {
                            visible: settingsSection === "General"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "PROXY CORES"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Text { text: "Default core for new Instances"; color: textPrimary; font.pixelSize: 12 }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: ["Xray", "sing-box"]
                                    currentIndex: coreDeck.appSettings.defaultCore === "sing-box" ? 1 : 0
                                    onActivated: coreDeck.setDefaultCoreFromUi(currentText)
                                }
                                Item { Layout.fillHeight: true }
                                Button { text: "Open Core Manager"; onClicked: { pageName = "Core Manager"; coreDeck.openPageFromUi(4) } }
                            }
                        }
                        Rectangle {
                            visible: settingsSection === "Backup & Data"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "BACKUP & DATA"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Text { text: coreDeck.appSettings.dataPath; color: textMuted; font.pixelSize: 11; font.family: window.codeFontFamily; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
                                Item { Layout.fillHeight: true }
                                RowLayout {
                                    Button { text: "Backup data…"; highlighted: true; onClicked: window.backupDataArchive() }
                                    Button { text: "Restore backup…"; onClicked: window.restoreDataArchive() }
                                }
                            }
                        }
                        Rectangle {
                            visible: settingsSection === "Updates"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "UPDATES"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Text { text: "Installed application version: " + coreDeck.appSettings.version; color: textPrimary; font.pixelSize: 13 }
                                Item { Layout.fillHeight: true }
                                RowLayout {
                                    Button { text: "CoreDeck releases"; onClicked: coreDeck.openReleasesFromUi() }
                                    Button { text: "Core updates"; onClicked: { pageName = "Core Manager"; coreDeck.openPageFromUi(4) } }
                                }
                            }
                        }
                        Rectangle {
                            visible: settingsSection === "Advanced"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            color: card
                            border.color: line
                            radius: window.cardRadius
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text { text: "ADVANCED"; color: textMuted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8 }
                                Text { text: "Edit raw core configuration or per-Instance DNS and routing overrides."; color: textPrimary; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Item { Layout.fillHeight: true }
                                RowLayout {
                                    Button { text: "Config Editor"; onClicked: { pageName = "Config Editor"; configEditorSelectedInstance = coreDeck.selectedInstanceId; coreDeck.openPageFromUi(8); coreDeck.openConfigEditorFromUi(configEditorSelectedInstance, configEditorSelectedMode); configEditorText = coreDeck.configEditorJson } }
                                    Button { text: "DNS / Routing"; onClicked: window.openDnsRouting(coreDeck.selectedInstanceId) }
                                }
                            }
                        }
                            }
                        }
                    }
                }
    FileDialog {
        id: coreBinaryDialog
        title: corePathTarget === "xray" ? "Select Xray-core executable" : "Select sing-box executable"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Executable files (*)", "All files (*)"]
        onAccepted: {
            var localPath = selectedFile.toLocalFile()
            if (!localPath.length) localPath = selectedFile.toString()
            if (corePathTarget === "xray") xrayCorePath.text = localPath
            else singBoxCorePath.text = localPath
        }
    }
    FileDialog {
        id: logsExportDialog
        title: "Export logs"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "log"
        nameFilters: ["Log files (*.log)", "Text files (*.txt)"]
        onAccepted: {
            var saved = coreDeck.saveTextFileFromUi(window.logsDisplayText, selectedFile.toString())
            window.logsStatus = saved ? "Log exported." : "Log export failed."
        }
    }
    Dialog {
        id: subscriptionEditorDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(520, parent ? parent.width - 32 : 520)
        title: "Add Subscription"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: ColumnLayout {
            spacing: 10
            Text { text: "SUBSCRIPTION DETAILS"; color: textMuted; font.pixelSize: 10; font.bold: true }
            TextField { id: subscriptionNameField; Layout.fillWidth: true; placeholderText: "Subscription name" }
            TextField { id: subscriptionUrlField; Layout.fillWidth: true; placeholderText: "https://example.com/subscription" }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Update interval (minutes)"; color: textPrimary; font.pixelSize: 11 }
                SpinBox { id: subscriptionIntervalField; from: 5; to: 10080; value: 360; editable: true }
            }
            CheckBox { id: subscriptionEnabledField; text: "Enable automatic refresh"; checked: true }
        }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button {
                text: editingSubscriptionId.length ? "Save changes" : "Add Subscription"
                highlighted: true
                onClicked: if (coreDeck.saveSubscriptionFromUi(editingSubscriptionId, subscriptionNameField.text, subscriptionUrlField.text, subscriptionIntervalField.value, subscriptionEnabledField.checked)) subscriptionEditorDialog.accept()
            }
            onRejected: subscriptionEditorDialog.reject()
        }
    }
    Dialog {
        id: serverDeleteDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(440, parent ? parent.width - 32 : 440)
        title: "Remove Server"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: Text { text: "Remove this server? If it is assigned to an Instance or used by a Proxy Chain, CoreDeck will prevent deletion until those dependencies are resolved."; color: textPrimary; wrapMode: Text.WordWrap }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button { text: "Remove"; highlighted: true; onClicked: { coreDeck.removeServerFromUi(coreDeck.selectedProfileId, pendingDeleteServerId); serverDeleteDialog.accept() } }
            onRejected: serverDeleteDialog.reject()
        }
    }
    Dialog {
        id: subscriptionDeleteDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(420, parent ? parent.width - 32 : 420)
        title: "Remove Subscription"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: Text { text: "Remove this subscription and its managed server list?"; color: textPrimary; wrapMode: Text.WordWrap }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button { text: "Remove"; highlighted: true; onClicked: { if (coreDeck.removeSubscriptionFromUi(pendingDeleteSubscriptionId)) subscriptionDeleteDialog.accept() } }
            onRejected: subscriptionDeleteDialog.reject()
        }
    }
    Dialog {
        id: aboutDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(500, parent ? parent.width - 32 : 500)
        title: "About CoreDeck"
        standardButtons: Dialog.Ok
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: ColumnLayout {
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                Rectangle { width: 44; height: 44; radius: 10; color: accent
                    Text { anchors.centerIn: parent; text: "◇"; color: onAccent; font.pixelSize: 26; font.bold: true }
                }
                ColumnLayout {
                    Text { text: "CoreDeck"; color: textPrimary; font.pixelSize: 20; font.bold: true }
                    Text { text: "Multi-Instance Proxy Manager"; color: textMuted; font.pixelSize: 11 }
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: line }
            Text { text: "A lightweight Linux-first proxy client with independent Instances, Profiles, Xray and sing-box runtime support."; color: textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Text { text: "C++20 · Qt 6 · Qt Quick"; color: textMuted; font.pixelSize: 10 }
        }
    }
    FileDialog {
        id: backupFileDialog
        title: "Back up CoreDeck data"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "sqlite"
        nameFilters: ["CoreDeck backup (*.sqlite)"]
        currentFile: "file:///CoreDeck-backup.sqlite"
        onAccepted: coreDeck.backupDataToFile(selectedFile.toString())
    }
    FileDialog {
        id: restoreFileDialog
        title: "Restore CoreDeck backup"
        fileMode: FileDialog.OpenFile
        nameFilters: ["SQLite backup (*.sqlite *.db)", "All files (*)"]
        onAccepted: coreDeck.restoreDataFromFile(selectedFile.toString())
    }
    FileDialog {
        id: chainImportFileDialog
        title: "Import Proxy Chain archive"
        fileMode: FileDialog.OpenFile
        nameFilters: ["CoreDeck Proxy Chain (*.coredeck-chain.json *.json)", "All files (*)"]
        onAccepted: {
            if (!coreDeck.importProxyChainFromFile(selectedFile.toString())) proxyChainFeedbackDialog.open()
        }
    }
    FileDialog {
        id: chainExportFileDialog
        title: "Export Proxy Chain archive"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "coredeck-chain.json"
        nameFilters: ["CoreDeck Proxy Chain (*.coredeck-chain.json)", "JSON files (*.json)"]
        onAccepted: {
            if (!coreDeck.exportProxyChainToFile(exportingChainProfileId, exportingChainId, selectedFile.toString())) proxyChainFeedbackDialog.open()
        }
    }
    FileDialog {
        id: profileImportFileDialog
        title: "Import Profile archive"
        fileMode: FileDialog.OpenFile
        nameFilters: ["CoreDeck Profile (*.coredeck-profile.json *.json)", "All files (*)"]
        onAccepted: {
            if (coreDeck.importProfileFromFile(selectedFile.toString())) {
                pageName = "Profile"
                profileServersVisible = false
                profileTab = "Manual"
            }
        }
    }
    FileDialog {
        id: themeExportFileDialog
        title: "Export CoreDeck theme"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CoreDeck Theme (*.coredeck-theme.json)", "JSON files (*.json)"]
        currentFile: "file:///coredeck-theme.coredeck-theme.json"
        onAccepted: themeStatus = coreDeck.saveTextFileFromUi(window.themeTokensJson(), selectedFile.toString())
            ? "Theme exported successfully."
            : "Could not export the theme file."
    }
    FileDialog {
        id: themeImportFileDialog
        title: "Import CoreDeck theme"
        fileMode: FileDialog.OpenFile
        nameFilters: ["CoreDeck Theme (*.coredeck-theme.json *.json)", "All files (*)"]
        onAccepted: {
            const imported = coreDeck.importThemeFromFile(selectedFile.toString())
            themeStatus = imported ? "Theme imported successfully." : "Invalid theme file. Choose a valid CoreDeck theme JSON."
            if (imported) { pendingTheme = coreDeck.currentTheme; pendingAccent = coreDeck.currentAccent }
        }
    }
    FileDialog {
        id: profileExportFileDialog
        title: "Export Profile archive"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "coredeck-profile.json"
        nameFilters: ["CoreDeck Profile (*.coredeck-profile.json)", "JSON files (*.json)"]
        onAccepted: coreDeck.exportProfileToFile(exportingProfileId, selectedFile.toString())
    }
    Dialog {
        id: proxyChainFeedbackDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(460, parent ? parent.width - 32 : 460)
        title: "Proxy Chain"
        standardButtons: Dialog.Ok
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: Text { text: proxyChainStatus; color: textPrimary; wrapMode: Text.WordWrap }
    }
    Dialog {
        id: dnsRoutingDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(820, parent ? parent.width - 40 : 820)
        height: Math.min(700, parent ? parent.height - 40 : 700)
        title: "DNS & Routing"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: ColumnLayout {
            spacing: 10
            Text { text: "DNS JSON object · " + dnsInstanceName.text; color: textPrimary; font.pixelSize: 17; font.bold: true }
            TextArea {
                id: dnsJsonField
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 140
                wrapMode: TextEdit.NoWrap
                font.family: window.codeFontFamily
                font.pixelSize: 11
                color: textPrimary
                background: Rectangle { color: panel; border.color: line; radius: 6 }
            }
            Text { text: "Additional routing rules JSON array"; color: textPrimary; font.pixelSize: 13; font.bold: true }
            TextArea {
                id: routingJsonField
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 180
                wrapMode: TextEdit.NoWrap
                font.family: window.codeFontFamily
                font.pixelSize: 11
                color: textPrimary
                background: Rectangle { color: panel; border.color: line; radius: 6 }
            }
            Text { text: dnsRoutingStatus; color: dnsRoutingStatus.indexOf("saved") >= 0 ? success : warn; font.pixelSize: 10; wrapMode: Text.WordWrap }
        }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button {
                text: "Save DNS & Routing"
                highlighted: true
                onClicked: {
                    if (coreDeck.saveDnsRoutingFromUi(dnsEditingInstanceId, dnsJsonField.text, routingJsonField.text)) {
                        
                        dnsRoutingDialog.accept()
                    }
                }
            }
            onRejected: dnsRoutingDialog.reject()
        }
    }
    Dialog {
        id: instanceDeleteDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(440, parent ? parent.width - 32 : 440)
        title: "Remove Instance"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: Text {
            text: "Remove this Instance? Its generated configurations and local logs will also be deleted. This cannot be undone."
            color: textPrimary
            wrapMode: Text.WordWrap
        }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button {
                text: "Remove Instance"
                highlighted: true
                onClicked: {
                    coreDeck.removeInstanceFromUi(pendingDeleteInstanceId)
                    instanceDeleteDialog.accept()
                }
            }
            onRejected: instanceDeleteDialog.reject()
        }
    }
    Dialog {
        id: profileDeleteDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(420, parent ? parent.width - 32 : 420)
        title: "Delete Profile"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: Text {
            text: "Delete this Profile and all of its servers and subscriptions? This action cannot be undone."
            color: textPrimary
            wrapMode: Text.WordWrap
        }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button {
                text: "Delete Profile"
                highlighted: true
                onClicked: {
                    if (coreDeck.deleteProfileFromUi(pendingDeleteProfileId)) {
                        pageName = "Profile"
                        profileDeleteDialog.accept()
                    }
                }
            }
            onRejected: profileDeleteDialog.reject()
        }
    }
    Dialog {
        id: profileEditorDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(440, parent ? parent.width - 32 : 440)
        title: "Create Profile"
        standardButtons: Dialog.Cancel
        background: Rectangle { color: card; border.color: line; radius: window.cardRadius }
        contentItem: ColumnLayout {
            spacing: 10
            Text { text: profileEditorDialog.title; color: textPrimary; font.pixelSize: 18; font.bold: true }
            TextField { id: profileNameField; Layout.fillWidth: true; placeholderText: "Profile name"; onAccepted: profileEditorDialog.accept() }
        }
        footer: DialogButtonBox {
            standardButtons: DialogButtonBox.Cancel
            Button {
                text: editingProfileId.length ? "Save changes" : "Create Profile"
                highlighted: true
                enabled: profileNameField.text.trim().length > 0
                onClicked: if (coreDeck.saveProfileFromUi(profileNameField.text, editingProfileId)) profileEditorDialog.accept()
            }
            onRejected: profileEditorDialog.reject()
        }
    }
    LocalHopDialog { id: localHopPopup; uiScaleFactor: window.uiScaleFactor; cardRadius: window.cardRadius; customThemeTokens: window.customThemeTokens }
    ImportServersDialog { id: importServersDialog; codeFontFamily: window.codeFontFamily; uiScaleFactor: window.uiScaleFactor; cardRadius: window.cardRadius; customThemeTokens: window.customThemeTokens }
    ServerEditorDialog { id: serverEditorDialog; localHopDialog: localHopPopup; codeFontFamily: window.codeFontFamily; uiScaleFactor: window.uiScaleFactor; cardRadius: window.cardRadius; customThemeTokens: window.customThemeTokens; onImportRequested: Qt.callLater(function() { importServersDialog.openForCreate() }) }
    Connections {
        target: coreDeck
        function onUiDataChanged() {
            if (coreDeck.selectedProfileId.length === 0 && pageName === "Profile") pageName = "Dashboard"
            var focusedIndex = coreDeck.instances.findIndex(function(instance) { return instance.id === coreDeck.selectedInstanceId }); if (activeInstanceBox.currentIndex !== focusedIndex) activeInstanceBox.currentIndex = focusedIndex
            if (pageName === "Instances" && loadedInstanceId !== coreDeck.selectedInstanceId) window.loadSelectedInstance()
        }
    }
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; color: "transparent"; z: 100
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeHorCursor; onPressed: coreDeck.startWindowResize(0) }
    }
    Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; color: "transparent"; z: 100
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeHorCursor; onPressed: coreDeck.startWindowResize(1) }
    }
    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 5; color: "transparent"; z: 100
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeVerCursor; onPressed: coreDeck.startWindowResize(2) }
    }
    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 5; color: "transparent"; z: 100
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeVerCursor; onPressed: coreDeck.startWindowResize(3) }
    }
    Rectangle { anchors.left: parent.left; anchors.top: parent.top; width: 8; height: 8; color: "transparent"; z: 101
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeFDiagCursor; onPressed: coreDeck.startWindowResize(4) }
    }
    Rectangle { anchors.right: parent.right; anchors.top: parent.top; width: 8; height: 8; color: "transparent"; z: 101
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeBDiagCursor; onPressed: coreDeck.startWindowResize(5) }
    }
    Rectangle { anchors.left: parent.left; anchors.bottom: parent.bottom; width: 8; height: 8; color: "transparent"; z: 101
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeBDiagCursor; onPressed: coreDeck.startWindowResize(6) }
    }
    Rectangle { anchors.right: parent.right; anchors.bottom: parent.bottom; width: 8; height: 8; color: "transparent"; z: 101
        MouseArea { anchors.fill: parent; cursorShape: Qt.SizeFDiagCursor; onPressed: coreDeck.startWindowResize(7) }
    }
    Timer {
        id: liveConnectionsRefreshTimer
        interval: 2000
        repeat: true
        running: pageName === "Traffic Monitor"
        onTriggered: window.refreshLiveConnections()
    }
    Timer {
        id: logsRefreshTimer
        interval: 2000
        repeat: true
        running: pageName === "Logs" && !logsPaused
        onTriggered: window.refreshLogView()
    }
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: {
            coreDeck.refreshUiData()
            var now = Date.now()
            if (!window.lastTrafficSampleAt || now - window.lastTrafficSampleAt >= 5000) {
                var next = window.bandwidthHistory.slice()
                var byInstance = {}
                for (var i = 0; i < coreDeck.instances.length; ++i) {
                    var instance = coreDeck.instances[i]
                    byInstance[instance.id] = {
                        up: Number(instance.uploadRate || 0) / 1024,
                        down: Number(instance.downloadRate || 0) / 1024
                    }
                }
                next.push({
                    time: now,
                    up: coreDeck.dashboardTraffic.uploadRate / 1024,
                    down: coreDeck.dashboardTraffic.downloadRate / 1024,
                    byInstance: byInstance
                })
                if (next.length > 17280) next.shift()
                window.bandwidthHistory = next
                window.lastTrafficSampleAt = now
                bandwidthChart.requestPaint()
                trafficChart.requestPaint()
            }
        }
    }
}
        }
        }
    }
    }

    Item {
        id: windowPopupLayer
        parent: Overlay.overlay
        anchors.fill: parent
        z: 10000
        property int openMenuCount: 0

        function closeAllMenus() {
            for (let i = windowPopupLayer.children.length - 1; i >= 0; --i) {
                const child = windowPopupLayer.children[i]
                if (child !== dismissArea && child.visible && typeof child.close === "function")
                    child.close()
            }
        }

        MouseArea {
            id: dismissArea
            anchors.fill: parent
            z: 0
            enabled: windowPopupLayer.openMenuCount > 0
            acceptedButtons: Qt.AllButtons
            onClicked: windowPopupLayer.closeAllMenus()
        }

        Keys.onEscapePressed: closeAllMenus()
    }

}
