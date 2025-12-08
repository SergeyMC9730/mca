
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

import { mcaTrSelectLanguage, mcaTrGet } from "./mca-translation.js";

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
        "CaptainIceman", "ChatGBT", "Chewy27", "ClonLP",
        "Crafter_Keegan", "Crimson_Aught", "Cult_Mechanicus",
        "Eilidh23", "EpicBaby", "Freeman77", "Freskooo",
        "Ghostis_", "Glow90", "helpimdeadinside", "Java64Bit",
        "Jes4", "JesusMRS", "Jibletz", "Jmancino2",
        "jriver_15", "Kendon", "KevinGriffioen", "Link03",
        "LordOfTheShadows", "major_Cozmic", "Marmo_D", "maurermz",
        "MrSlimeDiamond", "Netrom5", "Okibdoki", "Ownagecat",
        "pojoj", "RetroLilly", "Rufas", "SanityBGon",
        "ScarClaw72", "SholQut", "SlothCubing", "TurtleCobra",
        "Swissm4n", "Teaacup", "TenderGloveBoy", "theschlozmeister",
        "Tindwcel", "Txkeykeeper", "Unkle_Genny", "usernamewill",
        "watertriber", "Xanpi3000", "Xyginator", "yourshadowdr",
        "_deckard", "ClonLP"
    ],
    staff_admins: [
        "14mRh4X0r", "AlphaAlex115", "Anna_28", "BastetFurry",
        "BryBer", "chivalrousWeasel", "Cosmic_potato_04", "darkdiplomat",
        "dorn284", "doublehelix457", "Eclypto18", "FuzbolMC",
        "jimmyd93", "Krenath", "lacrosse1991", "LewisD95",
        "Lothendal", "Flippeh", "Luuuuuuuuk", "MattyQ",
        "nosefish", "rtkwe", "SenatorApple", "shobble",
        "SlowRiot", "SnappyMuppetman", "stromhurst", "techkid6",
        "Ted1246", "TheDemetri", "The_Jackal_249", "tyhdefu",
        "Void42_", "WaffleNomster", "werdnaz", "winx51",
        "zfleming1", "Zomon333"
    ],
    ban_reason_table: {},
    banned_messages: [],
    prev_timestamp: 0,
    search_mode: 0,
    search_username: "",
    ui_modified_elements: []
}

var idsToMonths = []

var host = window.location.protocol + "//" + window.location.host;

function mcaSwitchTheme() {
    document.body.classList.toggle("dark_mode");
    localStorage.setItem("wbTheme", document.body.classList.contains("dark_mode") + 0);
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
        day: 'numeric'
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
        mca_state.ban_reason_table[username] = `${mcaTrGet("mca.player.ban.resolving.fail")} ${username}`;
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

function mcaAppendChat(mlist = ["", ""]) {
    var dateSelectObj = document.getElementById("messages");
    var unresolvedMessages = {};

    function setAttribute(element, attr, value) {
        element.setAttribute(attr, mcaEscapeHtml(value));
    }

    if (mlist.length == 0 && !document.getElementById("mca_messages_end")) {
        const dateDiv = document.createElement("div");
        dateDiv.className = "mca_new_day_title";
        dateDiv.textContent = mcaTrGet("mca.search.no_results");
        dateDiv.id = "mca_messages_end";
        dateSelectObj.appendChild(dateDiv);
        return;
    }

    mlist.forEach((message) => {
        const elements = message.split(" ");

        if (elements.length < 4) {
            console.warn("received invalid entry:", message);
            return;
        }

        const timestamp = parseInt(elements[2], 10);
        const time = new Date(timestamp * 1000).toTimeString().split(' ')[0];
        const nickname = elements[1];
        const content = elements.slice(3).join(' ');

        var dbClassName = "mca_message";
        var dmClassName = "mca_message_content";
        var duClassName = "mca_message_author";
        var deClassName = "mca_event";
        var banned = false;

        if (mca_state.banlist.includes(nickname)) {
            dbClassName = "mca_message_banned";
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

            const contentDiv = document.createElement('div');
            contentDiv.className = dmClassName;
            contentDiv.textContent = content;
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

            dateSelectObj.appendChild(messageDiv);
            mca_state.last_message = messageDiv;

        } else if (elements[0] == "E") {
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

            dateSelectObj.appendChild(messageDiv);
            mca_state.last_message = messageDiv;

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
        mca_state.banlist = blist.banned_players;
    }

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
                `${host}/api/mca/v1/get_user_logs/?name=${mca_state.search_username}&page=${mca_state.page}`
            )
            const ylist = await ylist_raw.json()

            mcaAppendChat(ylist)
            break;
        }
    }
}

async function mcaOpenListing() {
    const scrY = window.scrollY;
    const scrX = window.scrollX;

    var dateSelectObj = document.getElementById("messages");
    dateSelectObj.innerHTML = '';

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
            dateDiv.textContent = `${mcaTrGet("mca.search.username")} (${mca_state.search_username})`;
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

    mcaOpenListing()
}

window.mcaSearchByUsername = mcaSearchByUsername;
window.mcaSearchByDate = mcaSearchByDate;
window.mcaSwitchTheme = mcaSwitchTheme;

mca_state.staff_mods = mcaLowercaseArray(mca_state.staff_mods)
mca_state.staff_admins = mcaLowercaseArray(mca_state.staff_admins)

export function mcaInit(language = "") {
    mcaTrSelectLanguage(language);
    idsToMonths = mcaTrGet("mca.ui.month_lookup");
    mcaUpdateYear()

    setInterval(() => {
        if (mcaElementInViewport(mca_state.last_message) && !document.getElementById("mca_messages_end")) {
            mca_state.page++;
            mcaCreateListingRequest()
        }
    }, 500)
    setInterval(() => {
        var elements = document.querySelectorAll('.mca_page');
        if (window.innerHeight > window.innerWidth) {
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

    mcaSyncTheme();
}