
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

"use strict";

import { mcaTrSelectLanguage, mcaTrGet, mcaTrGetEntries, mcaTrGetExt } from "./mca-translation.js";
import { mcaIsMobile } from "./mca-extra.js";

var mca_state = {
    selected_year: "23",
    selected_month: "1",
    selected_day: "1",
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
        "_deckard", "_semilight"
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
    current_messages: [],
    filter_enabled: false,
    sort_alg: 0,
    filter_prev_position: 0,
    have_active_request: false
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
    var screenshot_label = document.getElementById("mca-screenshot-label");

    if (mca_state.ui_selected_elements.length == 0) {
        screenshot_btn.disabled = true;
        screenshot_label.textContent = mcaTrGet("mca.screenshot.chk1");
    } else {
        screenshot_btn.disabled = undefined;
        screenshot_label.textContent = "";
    }
}

function mcaSelectChatMessage(ctx = new HTMLElement) {
    if (mca_state.filter_enabled) return;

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
            // content = content
            //     .replace("joined the game", mcaTrGet("mca.chat.joined"))
            //     .replace("left the game", mcaTrGet("mca.chat.left"))
            //     .replace("was not allowed to connect", mcaTrGet("mca.chat.not_allowed"))
            //     .replace("Invalid username!", mcaTrGet("mca.chat.not_allowed.username"))
            //     .replace("Outdated client!", mcaTrGet("mca.chat.not_allowed.outdated"))
            //     .replace("Took too long to log in", mcaTrGet("mca.chat.not_allowed.too_long"))
            //     .replace("has made the advancement", mcaTrGet("mca.chat.advancement"))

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

async function mcaCreateListingRequest() {
    if (mca_state.banlist.length == 0) {
        const blist_raw = await fetch(
            `${host}/database.json`
        )
        const blist = await blist_raw.json();
        blist_raw.text();
        mca_state.banlist = blist.banned_players;
    }

    if (mca_state.filter_enabled) return;

    mca_state.have_active_request = true;
    switch (mca_state.search_mode) {
        case 0: {
            const ylist_raw = await fetch(
                `${host}/api/mca/v1/get_logs/?y=${mca_state.selected_year}&m=${mca_state.selected_month}&d=${mca_state.selected_day}&page=${mca_state.page}`
            )
            const ylist = await ylist_raw.json()

            mcaAppendChat(ylist)
            break;
        }
        case 1: {
            if (mca_state.search_username.length < 3) return;

            const ylist_raw = await fetch(
                `${host}/api/mca/v1/get_user_logs/?name=${mca_state.search_username}&page=${mca_state.page}&sort=${mca_state.sort_alg}`
            )
            const ylist = await ylist_raw.json()

            mcaAppendChat(ylist)
            break;
        }
    }
    mca_state.have_active_request = false;
}

async function mcaOpenListing() {
    mca_state.ui_selected_elements = [];
    mca_state.current_messages = [];
    mca_state.filter_enabled = false;
    mca_state.filter_prev_position = window.scrollY;

    const scrY = window.scrollY;
    const scrX = window.scrollX;

    var dateSelectObj = document.getElementById("messages");
    dateSelectObj.innerHTML = '';

    mca_state.ui_selected_elements = [];
    mcaUpdateActionList();

    mca_state.last_mid = 0
    mca_state.page = 1
    mca_state.prev_timestamp = 0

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
    mcaOpenListing()
}

async function mcaUpdateDay() {
    const ylist_raw = await fetch(
        `${host}/api/mca/v1/get_record/${mca_state.selected_year}/${mca_state.selected_month}`
    )
    const ylist = await ylist_raw.json()

    mca_state.selected_day = mcaUpdateDateSel("date_selector_d", "date_select_d", ylist, (new_value) => {
        mca_state.selected_day = new_value;
        mcaSearchByDate();
    })
    mcaSearchByDate();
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

    mcaUpdateDay();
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

    mcaUpdateMonth();

    document.getElementById('date_selector_placeholder').style.display = 'none';
}

function mcaSearchByUsername() {
    var input = document.getElementById("mca_username_input");

    mca_state.search_mode = 1;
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

    var btn = document.getElementById("mca-screenshot-btn")
    if (mca_state.filter_enabled) {
        btn.textContent = mcaTrGet("mca.filter.all")
    } else {
        btn.textContent = mcaTrGet("mca.filter.only")
        console.log(mca_state.filter_prev_position);
        window.scrollTo(0, mca_state.filter_prev_position)
    }

    if (mca_state.filter_enabled) {

    }
}

window.mcaSearchByUsername = mcaSearchByUsername;
window.mcaSearchByDate = mcaSearchByDate;
window.mcaSwitchTheme = mcaSwitchTheme;
window.mcaSelectChatMessage = mcaSelectChatMessage;
window.mcaNextPage = mcaNextPage;
window.mcaPerformFiltering = mcaPerformFiltering;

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

export function mcaInit(language = "") {
    mcaSyncTheme();

    mcaTrSelectLanguage(language);

    mcaGetVersion();

    idsToMonths = mcaTrGet("mca.ui.month_lookup");
    mcaUpdateYear()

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
            mcaNextPage();
        }
    }, 500)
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
}
