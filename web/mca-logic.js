
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

"use strict";

// import { mcaTrSelectLanguage, mcaTrGet, mcaTrGetEntries, mcaTrGetExt, mcaTrGetLanguage } from "./mca-translation.js";
// import { mcaIsMobile } from "./mca-extra.js";

var mca_state = {
    selected_year: "23",
    selected_month: "01",
    selected_day: "01",
    last_mid: 0,
    page: 1,
    last_message: null,
    banlist: [],
    staff_mods: [
        "1Nubo", "2b2tLegends", "Abamacus", "AKSoapy29",
        "Azeur", "Bawest", "Beeraeka", "BenPotter8",
        "BillonPenny483", "Blacknightmon", "BlueBlaziken",
        "butternutbamboo",
        "CaptainIceman", "ChatGBT", "Chewy27", "ClonLP",
        "Crafter_Keegan", "Crimson_Aught", "Cult_Mechanicus",
        "Eilidh23", "EpicBaby", "ExtreemToukan", "Freeman77", "Freskooo",
        "Ghostis_", "Glow90", "GIJoseph1979", "helpimdeadinside", "HeyHasio", "Java64Bit",
        "Jes4", "JesusMRS", "Jibletz", "Jmancino2",
        "jriver_15", "Kendon", "KevinGriffioen",
        "major_Cozmic", "Marmo_D",
        "Netrom5", "Okibdoki",
        "pojoj", "Lilly_24", "Rufas", "SanityBGon",
        "ScarClaw72", "SholQut", "Skittlekid", "SlothCubing", "TurtleCobra",
        "spacecool", "Swissm4n", "TenderGloveBoy", "theschlozmeister",
        "Tindwcel", "Txkeykeeper", "Unkle_Genny", "Vostret",
        "watertriber", "Xanpi3000", "Xyginator", "yourshadowdr",
        "_deckard", "_semilight", "Axilie"
    ],
    staff_admins: [
        "14mRh4X0r", "AlphaAlex115", "Anna_28", "BastetFurry",
        "BryBer", "chivalrousWeasel", "Cosmic_potato_04", "darkdiplomat",
        "dorn284", "doublehelix457", "Eclypto18", "FuzbolMC",
        "jimmyd93", "Krenath", "lacrosse1991", "LewisD95",
        "Lothendal", "Flippeh", "Link03", "LordOfTheShadows",
        "maurermz", "MrSlimeDiamond",
        "nosefish", "rtkwe", "SenatorApple", "shobble",
        "SlowRiot", "SnappyMuppetman", "stromhurst", "techkid6", "Teaacup",
        "Ted1246", "TheDemetri", "The_Jackal_249", "tyhdefu",
        "Void42_", "WaffleNomster", "werdnaz", "winx51",
        "zfleming1", "Zomon333"
    ],
    ban_reason_table: {},
    banned_messages: [],
    prev_timestamp: 0,
    search_mode: 0,
    search_username: "",
    ui_modified_elements: [],
    ui_selected_elements: [],
    ui_hidden_elements: [],
    ui_temp_elements: [],
    current_messages: [],
    filter_enabled: false,
    sort_alg: 0,
    filter_prev_position: 0,
    have_active_request: false,
    embed_mode: false,
    dev_mode: false,
    mklink_action: false,
    embed_new: null,
    made_link: false,
    link_outdated: false,
    link_url: "",
    lock_autoupdating: false,
    view_kind: "date",
    listing_complete: false,
    live_available: false,
    live_enabled: false,
    live_cursor: 0,
    live_timer: null,
    live_polling: false,
    live_generation: 0,
    live_pending: [],
    live_rendered: new Set()
}

var idsToMonths = []

var host = window.location.protocol + "//" + window.location.host;

function mcaSwitchTheme() {
    document.body.classList.toggle("dark_mode");
    localStorage.setItem("wbTheme", document.body.classList.contains("dark_mode") + 0);
    if (document.body.classList.contains("dark_mode")) {
        document.documentElement.style.setProperty("--cell2-col", "#ffffff10")
        document.documentElement.style.setProperty("--cell3-col", "#000000ff")
    } else {
        document.documentElement.style.setProperty("--cell2-col", "#00000010")
        document.documentElement.style.setProperty("--cell3-col", "#ffffffff")
    }
}
function mcaSyncTheme() {
    const themeId = localStorage.getItem("wbTheme");
    var i = 0;
    while (i < themeId) {
        mcaSwitchTheme();
        i++;
    }
}

function mcaDayChanged(ts0 = 0, ts1 = 0) {
    const date1 = new Date(ts0 * 1000);
    const date2 = new Date(ts1 * 1000);

    var changes = {
        yearChanged: date1.getFullYear() != date2.getFullYear(),
        monthChanged: date1.getMonth() != date2.getMonth(),
        dayChanged: date1.getDate() != date2.getDate(),
    };

    return changes.dayChanged || changes.monthChanged || changes.yearChanged;
}
function mcaFormatDate(timestamp = 0) {
    const date = new Date(timestamp * 1000);
    return date.toLocaleDateString(mcaTrGet("mca.date.language"), {
        year: 'numeric',
        month: 'long',
        day: 'numeric',
        timeZone: 'UTC'
    });
}

function mcaLowercaseArray(ar) {
    let new_array = []
    ar.forEach(ael => {
        new_array.push(ael.toLowerCase());
    })
    return new_array;
}

function mcaElementInViewport(el) {
    if (el == null) return false;
    const rect = el.getBoundingClientRect();
    return (
        rect.top >= 0 &&
        rect.left >= 0 &&
        rect.bottom <= (window.innerHeight || document.documentElement.clientHeight) &&
        rect.right <= (window.innerWidth || document.documentElement.clientWidth)
    );
}

async function mcaFigureOutBanReason(username, messageDivArray = []) {
    console.log("figuring out ban reason for", username)
    return
    // const options = {
    //     method: 'GET',
    //     mode: 'no-cors'
    // };
    const reason_raw = await fetch(
        `https://minecraftonline.com/cgi-bin/getbanwhy.sh?${username}`
    )
    const reason_text = (await reason_raw.text())
    console.log(reason_raw, reason_text);
    if (reason_text.includes("NOTBANNED")) {
        console.log(`${username} is not banned`)
        mca_state.ban_reason_table[username] = mcaTrGet("mca.player.ban.resolving.fail", username);
        messageDivArray.forEach(div => {
            div.title = mca_state.ban_reason_table[username]
        })
        return;
    }
    const reason = reason_text.split(";")
    var reason_str = `${reason[0]}: ${reason.slice(2).join(";")}`
    console.log(`${username} -> ${reason_str}`)
    mca_state.ban_reason_table[username] = reason_str;
    messageDivArray.forEach(div => {
        div.title = reason_str
    })
}

function mcaEscapeHtml(str) {
    if (typeof str != "string") return "";
    const div = document.createElement('div');
    div.textContent = str;
    return div.innerHTML;
}

function mcaUpdateActionList() {
    var screenshot_btn = document.getElementById("mca-screenshot-btn");
    var link_btn = document.getElementById("mca-link-btn");
    var sfl_btn = document.getElementById("mca-sfl-btn");
    var screenshot_label = document.getElementById("mca-screenshot-label");

    if (mca_state.ui_selected_elements.length == 0) {
        screenshot_btn.disabled = true;
        link_btn.disabled = true;
        sfl_btn.disabled = true;
        screenshot_label.textContent = mcaTrGet("mca.screenshot.chk1");
        document.getElementById("mca-actions-br").hidden = undefined;
    } else {
        screenshot_btn.disabled = undefined;
        screenshot_label.textContent = "";
        document.getElementById("mca-actions-br").hidden = true;
        link_btn.disabled = undefined;
        if (mca_state.ui_selected_elements.length == 1) {
            sfl_btn.disabled = undefined;
        } else {
            sfl_btn.disabled = true;
        }
    }
}

function mcaSelectChatMessage(ctx = new HTMLElement) {
    if (mca_state.filter_enabled) return;
    if (mca_state.embed_mode && mca_state.embed_new == null) return;

    if (mca_state.made_link) {
        mca_state.link_outdated = true
        document.getElementById("mca-linker-label").textContent = mcaTrGet("mca.link.done.outdated");
    }

    var exists = [false, 0, null]
    mca_state.ui_selected_elements.forEach((el, idx) => {
        if (exists[0]) return;
        if (el.getAttribute("api_response") == ctx.getAttribute("api_response")) {
            exists[0] = true;
            exists[1] = idx;
            exists[2] = el;
        }
    })
    if (exists[0]) {
        mca_state.ui_selected_elements.splice(exists[1], 1);
        exists[2].style.border = "";
        var time = ctx.getElementsByClassName("mca_timestamp");
        for (var i = 0; i < time.length; i++) {
            var obj = time.item(i);
            obj.textContent = obj.textContent.replaceAll(mcaTrGet("mca.message.selected"), "");
        }
    } else {
        ctx.style.border = "3px dashed red"
        mca_state.ui_selected_elements.push(ctx);
        var time = ctx.getElementsByClassName("mca_timestamp");
        for (var i = 0; i < time.length; i++) {
            var obj = time.item(i);
            obj.textContent = mcaTrGet("mca.message.selected") + obj.textContent;
        }
    }

    console.log(mca_state.ui_selected_elements);

    mcaUpdateActionList();
}

function mcaAppendChat(mlist = ["", ""]) {
    var dateSelectObj = document.getElementById("messages");
    var unresolvedMessages = {};

    const mobile = mcaIsMobile();

    function setAttribute(element, attr, value) {
        element.setAttribute(attr, mcaEscapeHtml(value));
    }

    if (mlist.length == 1 && !document.getElementById("mca_messages_end")) {
        const dateDiv = document.createElement("div");
        dateDiv.className = "mca_new_day_title";
        dateDiv.textContent = mcaTrGet("mca.search.no_results");
        dateDiv.id = "mca_messages_end";
        dateSelectObj.appendChild(dateDiv);
        return;
    }

    mlist.forEach((message, index) => {
        if (typeof message != "string") return;

        const elements = message.split(" ");

        if (elements.length < 4) {
            console.warn("received invalid entry:", message);
            return;
        }

        const timestamp = parseInt(elements[2], 10);
        const time = new Date(timestamp * 1000).toISOString().slice(11, 19);
        const nickname = elements[1];
        var   content = elements.slice(3).join(' ');

        const mob_vars = ["mca_message_mobile_a", "mca_message_mobile_b"];
        const mob_vars_b = ["mca_message_banned_mobile_a", "mca_message_banned_mobile_b"];

        var dbClassName = (!mobile) ? "mca_message" : mob_vars[index % 2];
        var dmClassName = "mca_message_content";
        var duClassName = "mca_message_author";
        var deClassName = "mca_event";
        var banned = false;

        if (mca_state.banlist.includes(nickname)) {
            dbClassName = (!mobile) ? "mca_message_banned" : mob_vars_b[index % 2];
            dmClassName = "mca_message_content_banned";
            deClassName = "mca_event_banned";
            banned = true;
        }
        if (mca_state.staff_mods.includes(nickname.toLowerCase())) {
            duClassName = "mca_message_author_mod";
        }
        if (mca_state.staff_admins.includes(nickname.toLowerCase())) {
            duClassName = "mca_message_author_admin";
        }

        if (mcaDayChanged(mca_state.prev_timestamp, timestamp)) {
            const dateDiv = document.createElement("div");
            dateDiv.className = "mca_new_day_title";
            dateDiv.textContent = mcaFormatDate(timestamp);
            dateDiv.setAttribute("orig", mcaFormatDate(timestamp));
            dateSelectObj.appendChild(dateDiv);
        }
        mca_state.prev_timestamp = timestamp;

        if (elements[0] == "S") {
            const messageDiv = document.createElement('div');
            messageDiv.className = dbClassName;

            const timestampDiv = document.createElement('div');
            timestampDiv.className = "mca_timestamp";
            timestampDiv.id = "mca_timestamp";
            timestampDiv.textContent = time;
            messageDiv.appendChild(timestampDiv);

            const img = document.createElement('img');
            img.className = "mca_player_head";
            setAttribute(img, "src", `https://mineskin.eu/helm/${encodeURIComponent(nickname)}`);
            messageDiv.appendChild(img);

            const authorDiv = document.createElement('div');
            authorDiv.className = duClassName;
            authorDiv.textContent = nickname;
            messageDiv.appendChild(authorDiv);

            const html_content = mcaEscapeHtml(content);

            // style="color: blue;"

            const contentDiv = document.createElement('div');
            contentDiv.className = dmClassName;
            if (html_content == "*~**GG**~*") {
                function m(s, c) {
                    return `<div style="color: #${c}; display: inline-block">${s}</div>`
                }

                const inner = `${m('*', 'a80000')}${m('~', 'fc5454')}${m('*', 'fca800')}${m('*', 'fcfc54')}${m('G', '54fc54')}${m('G', '00a8a8')}${m('*', '54fcfc')}${m('*', '5454fc')}${m('~', 'a800a8')}${m('*', 'fc54fc')}`
                contentDiv.innerHTML = inner;
            } else {
                contentDiv.textContent = html_content
            }
            messageDiv.appendChild(contentDiv);

            if (banned) {
                const permDiv = document.createElement('div');
                permDiv.className = "mca_message_perm";
                permDiv.textContent = mcaTrGet("mca.player.ban.spoiler");
                messageDiv.appendChild(permDiv);

                if (mca_state.ban_reason_table[nickname]) {
                    messageDiv.title = mca_state.ban_reason_table[nickname];
                } else {
                    if (unresolvedMessages[nickname]) {
                        unresolvedMessages[nickname].push(messageDiv);
                    } else {
                        unresolvedMessages[nickname] = [messageDiv];
                    }
                    messageDiv.title = mcaTrGet("mca.player.ban.resolving");
                }
            }
            
            messageDiv.setAttribute("onclick", "mcaSelectChatMessage(this);");
            messageDiv.setAttribute("api_response", mlist[mlist.length - 1][index]);

            dateSelectObj.appendChild(messageDiv);
            mca_state.last_message = messageDiv;
            mca_state.current_messages.push(messageDiv);
        } else if (elements[0] == "E") {
            mcaTrGetEntries().forEach((entry) => {
                if (entry.includes(".chat.")) {
                    content = content.replace(mcaTrGetExt("en", entry), mcaTrGet(entry));
                }
            })

            const messageDiv = document.createElement('div');
            messageDiv.className = dbClassName;

            const timestampDiv = document.createElement('div');
            timestampDiv.className = "mca_timestamp";
            timestampDiv.textContent = time;
            messageDiv.appendChild(timestampDiv);

            const img = document.createElement('img');
            img.className = "mca_player_head";
            setAttribute(img, 'src', `https://mineskin.eu/helm/${encodeURIComponent(nickname)}`);
            messageDiv.appendChild(img);

            const eventDiv = document.createElement('div');
            eventDiv.className = deClassName;
            eventDiv.textContent = `${nickname} ${content}`;
            messageDiv.appendChild(eventDiv);

            messageDiv.setAttribute("onclick", "mcaSelectChatMessage(this);");
            messageDiv.setAttribute("api_response", mlist[mlist.length - 1][index]);

            dateSelectObj.appendChild(messageDiv);
            mca_state.last_message = messageDiv;
            mca_state.current_messages.push(messageDiv);

            if (banned) {
                if (mca_state.ban_reason_table[nickname]) {
                    messageDiv.title = mca_state.ban_reason_table[nickname];
                } else {
                    if (unresolvedMessages[nickname]) {
                        unresolvedMessages[nickname].push(messageDiv);
                    } else {
                        unresolvedMessages[nickname] = [messageDiv];
                    }
                    messageDiv.title = mcaTrGet("mca.player.ban.resolving");
                }
            }
        }
    });

    console.log("UNRESOLVED MESSAGES");
    console.log(unresolvedMessages);

    Object.keys(unresolvedMessages).forEach((un) => {
        mcaFigureOutBanReason(un, unresolvedMessages[un]);
    });
}


function mcaLiveSetStatus(mode) {
    const status = document.getElementById("mca-realtime-status");
    if (status) status.textContent = mcaTrGet("mca.live." + mode);
}

function mcaLiveTrackRendered(table) {
    if (!Array.isArray(table)) return;
    const count = Math.max(0, table.length - 1);
    mca_state.listing_complete = count < 100;
    const ids = table[table.length - 1];
    if (Array.isArray(ids)) {
        ids.forEach(id => {
            if (typeof id === "string") mca_state.live_rendered.add(id);
        });
    }
}

function mcaLiveRecordSender(rec) {
    if (!rec || typeof rec.message !== "string") return "";
    const parts = rec.message.trimEnd().split(" ");
    return parts.length >= 4 ? parts[1] : "";
}

function mcaLiveRecordMatches(rec) {
    if (!rec) return false;
    if (mca_state.view_kind === "date") {
        return Number(mca_state.selected_year) === rec.y &&
            Number(mca_state.selected_month) === rec.m &&
            Number(mca_state.selected_day) === rec.d;
    }
    if (mca_state.view_kind === "user" && mca_state.search_username.length >= 3) {
        const wanted = mca_state.search_username.replace(/[.\/\\]/g, "_").toLowerCase();
        return mcaLiveRecordSender(rec).toLowerCase() === wanted;
    }
    return false;
}

function mcaLiveApplyBan(rec) {
    if (!rec || !rec.ban) return;
    const nick = mcaLiveRecordSender(rec);
    if (!nick) return;
    if (rec.ban > 0) {
        if (!mca_state.banlist.includes(nick)) mca_state.banlist.push(nick);
    } else if (rec.ban < 0) {
        mca_state.banlist = mca_state.banlist.filter(name => name !== nick);
    }
}

function mcaLiveFlushPending() {
    if (!mca_state.live_enabled) return;
    const canAppend = (mca_state.view_kind === "date" || mca_state.view_kind === "user") &&
        !mca_state.embed_mode && !mca_state.filter_enabled && mca_state.listing_complete &&
        !(mca_state.view_kind === "user" && mca_state.sort_alg !== 0);
    if (!canAppend) {
        mcaLiveSetStatus(mca_state.live_pending.length ? "pending" : (
            (mca_state.view_kind === "date" || mca_state.view_kind === "user") ? "on" : "paused"));
        return;
    }
    const messages = [];
    const ids = [];
    const remaining = [];
    mca_state.live_pending.forEach(rec => {
        if (!mcaLiveRecordMatches(rec)) return;
        if (mca_state.live_rendered.has(rec.id)) return;
        if (!mca_state.listing_complete) { remaining.push(rec); return; }
        messages.push(rec.message.replace(/\n$/, ""));
        ids.push(rec.id);
    });
    if (remaining.length || !mca_state.listing_complete) {
        mca_state.live_pending = remaining;
        mcaLiveSetStatus("pending");
        return;
    }
    mca_state.live_pending = [];
    if (messages.length) {
        ids.forEach(id => mca_state.live_rendered.add(id));
        const end = document.getElementById("mca_messages_end");
        if (end) end.remove();
        mcaAppendChat([...messages, ids]);
    }
    mcaLiveSetStatus("on");
}

function mcaLiveDisable(available = mca_state.live_available) {
    mca_state.live_generation++;
    mca_state.live_enabled = false;
    mca_state.live_available = available;
    mca_state.live_pending = [];
    if (mca_state.live_timer) clearTimeout(mca_state.live_timer);
    mca_state.live_timer = null;
    const toggle = document.getElementById("mca-realtime-toggle");
    if (toggle) {
        toggle.checked = false;
        toggle.disabled = !available;
    }
    mcaLiveSetStatus(available ? "off" : "unavailable");
}

async function mcaLivePoll() {
    if (!mca_state.live_enabled) return;
    const generation = mca_state.live_generation;
    if (mca_state.live_polling) return;
    mca_state.live_polling = true;
    try {
        const params = new URLSearchParams({ since: String(mca_state.live_cursor) });
        if (mca_state.view_kind === "date") {
            params.set("y", String(mca_state.selected_year));
            params.set("m", String(mca_state.selected_month));
            params.set("d", String(mca_state.selected_day));
        } else if (mca_state.view_kind === "user" && mca_state.search_username.length >= 3) {
            params.set("name", mca_state.search_username);
        }
        const raw = await fetch(`${host}/api/mca/v1/get_updates?${params.toString()}`);
        if (!raw.ok) throw new Error("live HTTP " + raw.status);
        const data = await raw.json();
        if (generation !== mca_state.live_generation || !mca_state.live_enabled) return;
        if (!data.enabled) {
            mcaLiveDisable(false);
            return;
        }
        mca_state.live_cursor = data.cursor;
        if (data.reset) {
            mca_state.live_pending = [];
            if (mca_state.view_kind === "date" || mca_state.view_kind === "user") {
                await mcaOpenListing();
            }
        } else {
            let refresh = false;
            (data.records || []).forEach(rec => {
                mcaLiveApplyBan(rec);
                if (!mcaLiveRecordMatches(rec)) return;
                if (mca_state.view_kind === "user" && mca_state.sort_alg !== 0) {
                    refresh = true;
                    return;
                }
                if (!mca_state.live_rendered.has(rec.id)) {
                    mca_state.live_pending.push(rec);
                    if (mca_state.live_pending.length > 1000) mca_state.live_pending.shift();
                }
            });
            if (refresh) {
                mca_state.live_pending = [];
                await mcaOpenListing();
            } else {
                mcaLiveFlushPending();
            }
        }
    } catch (err) {
        if (generation === mca_state.live_generation && mca_state.live_enabled) {
            console.warn("live update poll failed", err);
        }
    } finally {
        mca_state.live_polling = false;
        if (generation === mca_state.live_generation && mca_state.live_enabled) {
            if (mca_state.live_timer) clearTimeout(mca_state.live_timer);
            mca_state.live_timer = setTimeout(mcaLivePoll, 1000);
        }
    }
}

async function mcaLiveToggle(enabled) {
    if (!enabled) {
        mcaLiveDisable();
        return;
    }
    const generation = ++mca_state.live_generation;
    mca_state.live_pending = [];
    try {
        const info_raw = await fetch(`${host}/api/mca/v1/get_live_info`);
        if (!info_raw.ok) throw new Error("live info HTTP " + info_raw.status);
        const info = await info_raw.json();
        if (generation !== mca_state.live_generation) return;
        if (!info.enabled) {
            mcaLiveDisable(false);
            return;
        }
        await mcaAskDatabase();
        mca_state.live_available = true;
        mca_state.live_enabled = true;
        mca_state.live_cursor = info.cursor;
        mcaLiveSetStatus("on");
        mcaLivePoll();
    } catch (err) {
        if (generation === mca_state.live_generation) mcaLiveDisable(false);
    }
}

async function mcaLiveInit() {
    const toggle = document.getElementById("mca-realtime-toggle");
    if (!toggle) return;
    toggle.checked = false;
    toggle.disabled = true;
    try {
        const info_raw = await fetch(`${host}/api/mca/v1/get_live_info`);
        const info = await info_raw.json();
        mca_state.live_available = !!info.enabled;
        mca_state.live_cursor = info.cursor || 0;
        toggle.disabled = !mca_state.live_available;
        toggle.addEventListener("change", () => mcaLiveToggle(toggle.checked));
        mcaLiveSetStatus(mca_state.live_available ? "off" : "unavailable");
    } catch (err) {
        mca_state.live_available = false;
        toggle.disabled = true;
        mcaLiveSetStatus("unavailable");
    }
}

async function mcaAskDatabase() {
    if (mca_state.banlist.length == 0) {
        const blist_raw = await fetch(
            `${host}/database.json`
        )
        const blistt = await blist_raw.text();
        if (blistt.length > 2) {
            const blist = JSON.parse(blistt);
            mca_state.banlist = blist.banned_players;
        }
    }
}

async function mcaCreateListingRequest() {
    await mcaAskDatabase();

    if (mca_state.filter_enabled) return;

    mca_state.have_active_request = true;
    switch (mca_state.search_mode) {
        case 0: {
            const ylist_raw = await fetch(
                `${host}/api/mca/v1/get_logs/?y=${mca_state.selected_year}&m=${mca_state.selected_month}&d=${mca_state.selected_day}&page=${mca_state.page}`
            )
            const ylist = await ylist_raw.json()
            mcaLiveTrackRendered(ylist);
            mcaAppendChat(ylist)
            break;
        }
        case 1: {
            if (mca_state.search_username.length < 3) {
                mca_state.have_active_request = false;
                return;
            }

            const ylist_raw = await fetch(
                `${host}/api/mca/v1/get_user_logs/?name=${mca_state.search_username}&page=${mca_state.page}&sort=${mca_state.sort_alg}`
            )
            const ylist = await ylist_raw.json()
            mcaLiveTrackRendered(ylist);
            mcaAppendChat(ylist)
            break;
        }
    }
    mca_state.have_active_request = false;
    if (mca_state.live_enabled) mcaLiveFlushPending();
}

function mcaPrepareListingCreation(a_page = 1) {
    mca_state.ui_selected_elements = [];
    mca_state.ui_hidden_elements = [];
    mca_state.current_messages = [];
    mca_state.ui_temp_elements = [];
    mca_state.filter_enabled = false;
    mca_state.filter_prev_position = window.scrollY;
    mca_state.made_link = false;
    mca_state.link_outdated = false;

    document.getElementById("mca-linker").hidden = true;
    document.getElementById("mca-linker-hr").hidden = true;

    const scrY = window.scrollY;
    const scrX = window.scrollX;

    var dateSelectObj = document.getElementById("messages");
    dateSelectObj.innerHTML = '';

    mca_state.ui_selected_elements = [];
    mcaUpdateActionList();

    mca_state.last_mid = 0
    mca_state.page = a_page
    mca_state.prev_timestamp = 0
    mca_state.listing_complete = false
    mca_state.live_rendered = new Set()
    mca_state.live_pending = []
}

async function mcaOpenListing() {
    if (mca_state.embed_mode) return;

    mcaPrepareListingCreation();

    var dateSelectObj = document.getElementById("messages");
    switch (mca_state.search_mode) {
        case 0: {
            const dateDiv = document.createElement("div");
            dateDiv.className = "mca_new_day_title";
            dateDiv.textContent = mcaTrGet("mca.search.date");
            dateSelectObj.appendChild(dateDiv);
            break;
        }
        case 1: {
            const dateDiv = document.createElement("div");
            dateDiv.className = "mca_new_day_title";
            dateDiv.textContent = mcaTrGet("mca.search.username", mca_state.search_username);
            dateSelectObj.appendChild(dateDiv);
            break;
        }
    }

    await mcaCreateListingRequest();

    window.scrollTo(scrX, scrY)
}

function mcaUpdateDateSel(_div_name, _selector_name, _num_list, _callback, _name_prefix = "", _name_conv_table = {}) {
    var dateSelectObj = document.getElementById(_selector_name);
    if (dateSelectObj) dateSelectObj.remove();

    const dateSelector = document.getElementById(_div_name);
    dateSelectObj = document.createElement('select');
    dateSelectObj.id = _selector_name

    _num_list.forEach((y) => {
        if (y <= 0) return;

        var opt = {
            value: `${y}`,
            text: `${_name_prefix}${y}`
        }
        if (Object.keys(_name_conv_table).length > 0) {
            if (isFinite(opt.text)) {
                opt.text = _name_conv_table[parseInt(opt.text)]
            } else {
                opt.text = _name_conv_table[opt.text]
            }
        }
        var option = document.createElement('option');
        option.value = opt.value;
        option.textContent = opt.text;
        dateSelectObj.appendChild(option);
    })

    dateSelectObj.addEventListener('change', function () {
        _callback(this.value)
    });

    dateSelector.appendChild(dateSelectObj);
    dateSelector.style.display = 'block';

    return dateSelectObj.children[0].value
}

function mcaSearchByDate() {
    mca_state.search_mode = 0
    mca_state.view_kind = "date"
    mcaOpenListing()
}

async function mcaUpdateDay() {
    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_record/${mca_state.selected_year}/${mca_state.selected_month}`
    )
    const ylist = await ylist_raw.json()

    mca_state.selected_day = mcaUpdateDateSel("date_selector_d", "date_select_d", ylist, (new_value) => {
        mca_state.selected_day = new_value;
        if (!mca_state.lock_autoupdating) {
            mcaSearchByDate();
        }
    })
    if (!mca_state.lock_autoupdating) {
        await mcaSearchByDate();
    }
}

async function mcaUpdateMonth() {
    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_record/${mca_state.selected_year}`
    )
    const ylist = await ylist_raw.json()

    mca_state.selected_month = mcaUpdateDateSel("date_selector_m", "date_select_m", ylist, (new_value) => {
        mca_state.selected_month = new_value;
        mcaUpdateDay();
    }, "", idsToMonths)

    await mcaUpdateDay();
}

async function mcaUpdateYear() {
    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_record`
    )
    const ylist = await ylist_raw.json()

    mca_state.selected_year = mcaUpdateDateSel("date_selector_y", "date_select_y", ylist, (new_value) => {
        mca_state.selected_year = new_value;
        mcaUpdateMonth();
    }, "20")

    await mcaUpdateMonth();

    document.getElementById('date_selector_placeholder').style.display = 'none';
}

function mcaSearchByUsername() {
    var input = document.getElementById("mca_username_input");

    mca_state.search_mode = 1
    mca_state.view_kind = "user";
    mca_state.search_username = input.value;

    const sortSelector = document.getElementById("mca_search_sorter");
    switch (sortSelector.value) {
        case "oldest": {
            mca_state.sort_alg = 0;
            break;
        }
        case "newest": {
            mca_state.sort_alg = 1;
            break;
        }
        case "newest-rev": {
            mca_state.sort_alg = 2;
            break;
        }
    }
    console.log("sort_alg=%d", mca_state.sort_alg);

    mcaOpenListing()
}

function mcaNextPage() {
    if (document.getElementById("mca_messages_end")) {
        console.log("no more pages available. refusing to fetch next page");
        return;
    }

    mca_state.page++;
    mcaCreateListingRequest()
}

function mcaHideElement(ctx = new HTMLElement) {
    ctx.style.display = "none";
}
function mcaShowElement(ctx = new HTMLElement) {
    ctx.style.display = "";
}

function mcaCopyData(ctx = new HTMLElement, index = 0) {
    const date = ctx.parentNode.getAttribute("orig");
    var result = `${date}:`
    const parent = ctx.parentNode.parentNode;
    for (var i = index + 1; i < parent.children.length; i++) {
        var time = "";
        var author = "";
        var content = "";
        var is_event = false;
        const nd = parent.children.item(i)
        if (
            (nd.className == "mca_message" || 
            nd.className == "mca_message_banned" ||
            nd.className == "mca_message_banned_mobile_a" ||
            nd.className == "mca_message_banned_mobile_b" ||
            nd.className == "mca_message_mobile_a" ||
            nd.className == "mca_message_mobile_b") &&
            nd.style.display != "none"
        ) {
            time = nd.getElementsByClassName("mca_timestamp").item(0).textContent;
            var tries = ["mca_message_author", "mca_message_author_mod", "mca_message_author_admin"]
            var found = false;
            tries.forEach(tr => {
                if (found) return;

                var nd2 = nd.getElementsByClassName(tr);
                if (nd2.length == 0) return;

                author = nd2.item(0).textContent;
                found = true
            })
            var nd3 = nd.getElementsByClassName("mca_event");
            if (nd3.length == 0) {
                nd3 = nd.getElementsByClassName("mca_event_banned");
            }
            if (nd3.length != 0) {
                is_event = true;
                content = nd3.item(0).textContent
            } else {
                tries = ["mca_message_content", "mca_message_content_banned"]
                found = false;
                tries.forEach(tr => {
                    if (found) return;

                    var nd2 = nd.getElementsByClassName(tr);
                    if (nd2.length == 0) return;

                    content = nd2.item(0).textContent;
                    found = true
                })
            }

            if (is_event) {
                result += `\n[${time}] ${content}`
            } else {
                result += `\n[${time}] <${author}> ${content}`
            }
        } else if (nd.className == "mca_new_day_title") {
            break;
        }
    }
    navigator.clipboard.writeText(result).then(() => {
        alert(mcaTrGet("mca.copy.success"));
    })
}
function mcaCopyDataForWiki(ctx = new HTMLElement, index = 0) {
    const date = ctx.parentNode.getAttribute("orig");
    var result = `'''${date}:'''`
    const parent = ctx.parentNode.parentNode;
    for (var i = index + 1; i < parent.children.length; i++) {
        var time = "";
        var author = "";
        var content = "";
        var is_event = false;
        const nd = parent.children.item(i)
        if (
            (nd.className == "mca_message" || 
            nd.className == "mca_message_banned" ||
            nd.className == "mca_message_banned_mobile_a" ||
            nd.className == "mca_message_banned_mobile_b" ||
            nd.className == "mca_message_mobile_a" ||
            nd.className == "mca_message_mobile_b") &&
            nd.style.display != "none"
        ) {
            time = nd.getElementsByClassName("mca_timestamp").item(0).textContent;
            var tries = ["mca_message_author", "mca_message_author_mod", "mca_message_author_admin"]
            var found = false;
            tries.forEach(tr => {
                if (found) return;

                var nd2 = nd.getElementsByClassName(tr);
                if (nd2.length == 0) return;

                author = nd2.item(0).textContent;
                found = true
            })
            var nd3 = nd.getElementsByClassName("mca_event");
            if (nd3.length == 0) {
                nd3 = nd.getElementsByClassName("mca_event_banned");
            }
            if (nd3.length != 0) {
                is_event = true;
                content = nd3.item(0).textContent
            } else {
                tries = ["mca_message_content", "mca_message_content_banned"]
                found = false;
                tries.forEach(tr => {
                    if (found) return;

                    var nd2 = nd.getElementsByClassName(tr);
                    if (nd2.length == 0) return;

                    content = nd2.item(0).textContent;
                    found = true
                })
            }

            if (is_event) {
                var nc = content.split(" ");
                author = nc[0]
                content = nc.slice(1).join(' ');
                result += `<br><code>{{User|${author}}} ${content}</code>`
            } else {
                result += `<br><code><{{User|${author}}}> ${content}</code>`
            }
        } else if (nd.className == "mca_new_day_title") {
            break;
        }
    }
    navigator.clipboard.writeText(result).then(() => {
        alert(mcaTrGet("mca.copy.success"));
    })
}

async function mcaPerformLinking() {
    if (mca_state.mklink_action) return;
    if (mca_state.ui_selected_elements.length == 0) return;

    mca_state.made_link = false;
    mca_state.link_outdated = false;
    mca_state.mklink_action = true;

    document.getElementById("mca-linker").hidden = true;
    document.getElementById("mca-linker-hr").hidden = true;
    document.getElementById("mca-linker-label").textContent = mcaTrGet("mca.link.done");

    var allowed_messages = [];
    mca_state.ui_selected_elements.forEach(msg => {
        allowed_messages.push(msg.getAttribute("api_response"))
    });

    try {
        const response = await fetch(`${host}/api/mca/v1/gen_embed`, {
            method: "POST",
            headers: {
                "Content-Type": "application/json" 
            },
            body: JSON.stringify(allowed_messages)
        });
        const rs = await response.text()
        if (rs.at(0) == '-') {
            alert(`${mcaTrGet("mca.link.error")}${mcaTrGet(`mca.link.${rs.at(1)}`)}`);
        } else {
            console.log(mcaTrGetLanguage());
            var suffix = (mcaTrGetLanguage() == "ru") ? "index-ru.html" : "";
            mca_state.link_url = `${host}/mca/${suffix}?e=${rs}`;
            document.getElementById("mca-linker-link").textContent = mca_state.link_url;
            document.getElementById("mca-linker").hidden = undefined;
            document.getElementById("mca-linker-hr").hidden = undefined;
            mca_state.made_link = true;
        }
    } catch (e) {
        mca_state.mklink_action = false;
        console.error(e);
    }

    mca_state.mklink_action = false;
}

function mcaPerformFiltering() {
    if (mca_state.ui_selected_elements.length == 0) return;

    if (!mca_state.filter_enabled) {
        mca_state.filter_prev_position = window.scrollY;
    }

    var allowed_messages = [];
    mca_state.ui_selected_elements.forEach(msg => {
        allowed_messages.push(msg.getAttribute("api_response"))
    });

    mca_state.current_messages.forEach(msg => {
        const id = msg.getAttribute("api_response");
        if (!allowed_messages.includes(id)) {
            if (!mca_state.filter_enabled) {
                mcaHideElement(msg)
            } else {
                mcaShowElement(msg)
            }
        } else {
            if (mca_state.filter_enabled) {
                msg.style.border = "3px dashed red"
                var time = msg.getElementsByClassName("mca_timestamp");
                for (var i = 0; i < time.length; i++) {
                    var obj = time.item(i);
                    obj.textContent = mcaTrGet("mca.message.selected") + obj.textContent;
                }
            } else {
                msg.style.border = "";
                var time = msg.getElementsByClassName("mca_timestamp");
                for (var i = 0; i < time.length; i++) {
                    var obj = time.item(i);
                    obj.textContent = obj.textContent.replaceAll(mcaTrGet("mca.message.selected"), "");
                }
            }
        }
    })

    mca_state.filter_enabled = !mca_state.filter_enabled;

    if (mca_state.filter_enabled) {
        if (true) {
            var dateSelectObj = document.getElementById("messages");
            if (dateSelectObj) {
                var prev_node = null;
                for (var i = 0; i < dateSelectObj.children.length; i++) {
                    const nd = dateSelectObj.children.item(i);
                    if (!nd) continue;
                    if (nd.style.display == "none") continue;

                    if (prev_node != null) {
                        if (nd.className == "mca_new_day_title" && prev_node.className == "mca_new_day_title") {
                            mcaHideElement(prev_node);
                            mca_state.ui_hidden_elements.push(prev_node);
                        }
                    }
                    prev_node = nd;
                }

                for (var i = 0; i < dateSelectObj.children.length; i++) {
                    const nd = dateSelectObj.children.item(dateSelectObj.children.length - i);
                    if (!nd) continue;
                    if (nd.style.display == "none") continue;

                    if (nd.className == "mca_new_day_title") {
                        mcaHideElement(prev_node); 
                        mca_state.ui_hidden_elements.push(prev_node);
                        break
                    }
                }

                for (var i = 0; i < dateSelectObj.children.length; i++) {
                    const nd = dateSelectObj.children.item(i);
                    if (!nd) continue;
                    if (nd.style.display == "none") continue;

                    if (nd.className == "mca_new_day_title") {
                        // <button onclick="mcaSearchByUsername()">Search</button>
                        // nd.innerHTML += `<button onclick="mcaSearchByUsername()">Search</button>`
                        var btn1 = document.createElement("button");
                        btn1.setAttribute("onclick", `mcaCopyData(this, ${i});`);
                        btn1.textContent = mcaTrGet("mca.copy.default");
                        var btn2 = document.createElement("button");
                        btn2.setAttribute("onclick", `mcaCopyDataForWiki(this, ${i});`);
                        btn2.textContent = mcaTrGet("mca.copy.wiki");
                        nd.appendChild(btn1);
                        nd.appendChild(btn2);
                        mca_state.ui_temp_elements.push(btn1);
                        mca_state.ui_temp_elements.push(btn2);
                    }
                }
            }

            mca_state.ui_selected_elements.forEach(nd => {
                mcaShowElement(nd)
            })
        }
    } else {
        mca_state.ui_hidden_elements.forEach(nd => {
            mcaShowElement(nd)
        })
        mca_state.ui_hidden_elements = [];
        mca_state.ui_temp_elements.forEach(nd => {
            nd.remove();
        })
        mca_state.ui_temp_elements = [];
    }

    var btn = document.getElementById("mca-screenshot-btn")
    if (mca_state.filter_enabled) {
        btn.textContent = mcaTrGet("mca.filter.all")
    } else {
        btn.textContent = mcaTrGet("mca.filter.only")
        console.log(mca_state.filter_prev_position);
        window.scrollTo(0, mca_state.filter_prev_position)
    }
}

function mcaCopyLink() {
    navigator.clipboard.writeText(mca_state.link_url).then(() => {
        alert(mcaTrGet("mca.copy.success"));
    })
}
function mcaCloseLinker() {
    document.getElementById("mca-linker").hidden = true;
    document.getElementById("mca-linker-hr").hidden = true;
}

async function mcaPrepareSearchSystem() {
    idsToMonths = mcaTrGet("mca.ui.month_lookup");
    await mcaUpdateYear()

    const sortSelector = document.getElementById("mca_search_sorter");
    sortSelector.addEventListener('change', function () {
        switch (this.value) {
            case "oldest": {
                mca_state.sort_alg = 0;
                break;
            }
            case "newest": {
                mca_state.sort_alg = 1;
                break;
            }
            case "newest-rev": {
                mca_state.sort_alg = 2;
                break;
            }
        }
        console.log("sort_alg=%d", mca_state.sort_alg);
    });

    setInterval(() => {
        if (mca_state.have_active_request) return
        if (mcaElementInViewport(mca_state.last_message) && !document.getElementById("mca_messages_end")) {
            if (!mca_state.embed_mode) {
                mcaNextPage();
            }
        }
    }, 500)
}

async function mcaPerformContextVisibility() {
    if (mca_state.ui_selected_elements.length != 1) return;

    var apir = "";
    mca_state.ui_selected_elements.forEach(msg => {
        apir = msg.getAttribute("api_response")
    });

    console.log(apir);

    mcaPrepareListingCreation();

    document.getElementById("mca-controller-date-1").hidden = undefined;
    document.getElementById("mca-controller-date-2").hidden = undefined;
    document.getElementById("mca-controller-user-1").hidden = undefined;
    document.getElementById("mca-controller-user-2").hidden = undefined;
    mca_state.view_kind = "context";

    if (mca_state.embed_mode) {
        await mcaPrepareSearchSystem();
    }

    var dateSelectObj = document.getElementById("messages");
    var dateDiv = document.createElement("div");
    dateDiv.className = "mca_new_day_title";
    dateDiv.textContent = mcaTrGet("mca.search.context");
    dateSelectObj.appendChild(dateDiv);

    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_context?mid=${apir}`
    );
    const ylist_text = await ylist_raw.text();
    if (ylist_text.at(0) == '-') {
        mcaPrepareListingCreation();

        var dateSelectObj = document.getElementById("messages");
        const dateDiv = document.createElement("div");
        dateDiv.className = "mca_new_day_title";
        dateDiv.textContent = mcaTrGet("mca.search.context.not-found");
        dateSelectObj.appendChild(dateDiv);
        return;
    }

    mca_state.lock_autoupdating = true;

    const datea = apir.split("_")[0].split(".");
    console.log(datea);
    mca_state.selected_year = parseInt(datea[0]);
    mca_state.selected_month = parseInt(datea[1]);
    mca_state.selected_day = parseInt(datea[2]);

    mca_state.embed_mode = false;
    mca_state.search_mode = 0;
    var p = parseInt(ylist_text);
    var times = 0;
    if (p == 1) {} else if (p == 2) {
        times = 1;
    } else if (p > 2) {
        times = 2;
    }

    p -= times;
    mcaPrepareListingCreation(p);

    console.log(p, times, parseInt(ylist_text))

    dateSelectObj = document.getElementById("messages");
    dateDiv = document.createElement("div");
    dateDiv.className = "mca_new_day_title";
    dateDiv.textContent = mcaTrGet("mca.search.date");
    dateSelectObj.appendChild(dateDiv);

    for (var i = 0; i < times; i++) {
        mca_state.page++;
        await mcaCreateListingRequest();
    }
    await mcaCreateListingRequest();

    await mcaUpdateMonth();
    await mcaUpdateDay();

    document.getElementById("date_select_y").value = datea[0];
    document.getElementById("date_select_m").value = datea[1];
    document.getElementById("date_select_d").value = datea[2];

    mca_state.selected_year = parseInt(datea[0]);
    mca_state.selected_month = parseInt(datea[1]);
    mca_state.selected_day = parseInt(datea[2]);

    console.log(mca_state.current_messages.length);

    mca_state.current_messages.forEach(msg => {
        var apir2 = msg.getAttribute("api_response")
        if (apir == apir2) {
            msg.scrollIntoView({ 
                behavior: "smooth",
                block: "center"
            });
        }
    })

    mca_state.lock_autoupdating = false;

    if (document.getElementById("mca_messages_end")) {
        document.getElementById("mca_messages_end").remove()
    }
}


window.mcaSearchByUsername = mcaSearchByUsername;
window.mcaSearchByDate = mcaSearchByDate;
window.mcaSwitchTheme = mcaSwitchTheme;
window.mcaSelectChatMessage = mcaSelectChatMessage;
window.mcaNextPage = mcaNextPage;
window.mcaPerformFiltering = mcaPerformFiltering;
window.mcaCopyData = mcaCopyData;
window.mcaCopyDataForWiki = mcaCopyDataForWiki;
window.mcaPerformLinking = mcaPerformLinking;
window.mcaCopyLink = mcaCopyLink;
window.mcaPerformContextVisibility = mcaPerformContextVisibility;
window.mcaCloseLinker = mcaCloseLinker;

mca_state.staff_mods = mcaLowercaseArray(mca_state.staff_mods)
mca_state.staff_admins = mcaLowercaseArray(mca_state.staff_admins)

async function mcaGetVersion() {
    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_web_info`
    )
    const ylist = await ylist_raw.json()
    var versionTag = document.getElementById("mca_version");
    versionTag.textContent = mcaTrGet("mca.version", ylist.api_version);
}

async function mcaEmbedCreate() {
    await mcaAskDatabase();

    if (mca_state.embed_new == null) {
        mcaAppendChat(window.message_table);
    } else {
        const ylist_raw = await fetch(
            `${host}/api/mca/v1/get_embed?uuid=${mca_state.embed_new}`
        )
        const text = await ylist_raw.text();
        if (text.at(0) == "-") {
            document.getElementById("mca-controller").hidden = true;
            document.getElementById("mca-controller-hr").hidden = true;
            document.getElementById("date_selector_placeholder_text").textContent = `${mcaTrGet("mca.link.error")}${mcaTrGet(`mca.link.read.${text.at(1)}`)}`
        } else {
            const j = JSON.parse(text);
            document.getElementById("date_selector_placeholder").hidden = true;
            mcaAppendChat(j);
        }
    }
}

function mcaInit(language = "") {
    const test = document.getElementById("mca-embed-instance");
    const test2 = document.getElementById("mca-embed-sync-theme");
    const urlParams = new URLSearchParams(window.location.search);
    if ((test && window.message_table) || (urlParams.has("e"))) {
        console.log("EMBED MODE")
        mca_state.embed_mode = true;
        mca_state.view_kind = "embed";
    }
    const liveBox = document.querySelector(".mca_realtime_toggle");
    if (liveBox && mca_state.embed_mode) liveBox.hidden = true;

    mcaTrSelectLanguage(language);

    if (!mca_state.embed_mode) {
        mcaSyncTheme();
        mcaGetVersion();
        mcaPrepareSearchSystem();
        mcaLiveInit();
    } else {
        if (test2 || urlParams.has("e")) {
            mcaSyncTheme();
        }
        if (urlParams.has("e")) {
            mcaGetVersion();
            document.getElementById("mca-description").hidden = true;
            document.getElementById("mca-controller-date-1").hidden = true;
            document.getElementById("mca-controller-date-2").hidden = true;
            document.getElementById("mca-controller-user-1").hidden = true;
            document.getElementById("mca-controller-user-2").hidden = true;
            // document.getElementById("mca-controller-hr").hidden = true;
            document.getElementById("mca-next-page-btn").hidden = true;
            document.getElementById("mca-embed-mode-buttons").hidden = undefined;
            mca_state.embed_new = urlParams.get("e");
        }
    }

    setInterval(() => {
        var elements = document.querySelectorAll('.mca_page');
        if (window.innerHeight > window.innerWidth || mcaIsMobile() || window.devicePixelRatio >= 1.5 || window.innerWidth <= 900) {
            if (elements.length > 0) {
                mca_state.ui_modified_elements = elements
            }
            elements.forEach(element => {
                if (element.classList.contains("mca_page")) {
                    element.classList.remove('mca_page');
                }
            });
        } else {
            mca_state.ui_modified_elements.forEach(element => {
                if (!element.classList.contains("mca_page")) {
                    element.classList.add('mca_page');
                }
            });
        }
    }, 100)
    
    if (mca_state.embed_mode) {
        mcaEmbedCreate();
    }
}

window.mca_state = mca_state;
window.mcaInit = mcaInit;