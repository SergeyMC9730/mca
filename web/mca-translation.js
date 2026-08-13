
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

import { sprintf } from "./mca-extra.js";

let MCA_LANGUAGE = "en";
const MCA_VALID_LANGS = ["en", "ru"]

const MCA_LOOKUP = {
    "mca.date.language": {
        "en": "en-US",
        "ru": "ru-RU"
    },
    "mca.player.ban.resolving.fail": {
        "en": "Not banned. Server have incomplete information about $.",
        "ru": "Не забанен. Сервер владеет неполной информацией об $."
    },
    "mca.player.ban.spoiler": {
        "en": "(Permanently banned)",
        "ru": "(Забанен навсегда)"
    },
    "mca.search.no_results": {
        "en": "No results :(",
        "ru": "Ничего не нашлось :("
    },
    "mca.player.ban.resolving" :{
        "en": "loading... please wait...",
        "ru": "загрузка... пожалуйста, подождите..."
    },
    "mca.search.date": {
        "en": "Searching by date...",
        "ru": "Поиск по дате..."
    },
    "mca.search.username": {
        "en": "Searching by username... ($)",
        "ru": "Поиск по имени игрока... ($)"
    },
    "mca.ui.month_lookup": {
        "en": {
            1: "January",
            2: "February",
            3: "March",
            4: "April",
            5: "May",
            6: "June",
            7: "July",
            8: "August",
            9: "September",
            10: "October",
            11: "November",
            12: "December",
        },
        "ru": {
            1: "Январь",
            2: "Февраль",
            3: "Март",
            4: "Апрель",
            5: "Май",
            6: "Июнь",
            7: "Июль",
            8: "Август",
            9: "Сентябрь",
            10: "Октябрь",
            11: "Ноябрь",
            12: "Декабрь",
        }
    }
}

export function mcaTrSelectLanguage(lang = "") {
    lang = lang.toLocaleLowerCase();

    if (!MCA_VALID_LANGS.includes(lang)) {
        console.error(`invalid lang ${lang}. valid are: ${MCA_VALID_LANGS.toString()}`);
        return false;
    }

    MCA_LANGUAGE = lang;
    return true;
}

export function mcaTrGet(str = "", ...args) {
    if (!mcaTrSelectLanguage(MCA_LANGUAGE)) return str;
    if (
        !Object.keys(MCA_LOOKUP).includes(str)
        ||
        !Object.keys(MCA_LOOKUP[str]).includes(MCA_LANGUAGE)
    ) {
        return str;
    }
    return sprintf(MCA_LOOKUP[str][MCA_LANGUAGE], args);
}