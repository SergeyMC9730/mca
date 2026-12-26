
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

"use strict";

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
    },
    "mca.version": {
        "en": "MCA version: $ | ",
        "ru": "Версия MCA: $ | "
    },
    "mca.live.unavailable": {
        "en": "live updates are not enabled on this server",
        "ru": "обновления в реальном времени не включены на сервере"
    },
    "mca.live.off": {
        "en": "off",
        "ru": "выключено"
    },
    "mca.live.on": {
        "en": "live — waiting for new messages",
        "ru": "включено — ожидание новых сообщений"
    },
    "mca.live.pending": {
        "en": "live — new messages will appear at the end of the page",
        "ru": "включено — новые сообщения появятся в конце страницы"
    },
    "mca.live.paused": {
        "en": "live — unavailable in this view",
        "ru": "включено — недоступно в этом режиме"
    },
    "mca.message.selected": {
        "en": "S ",
        "ru": "В "
    },
    "mca.chat.joined": {
        "en": "joined the game",
        "ru": "присоединился к игре"
    },
    "mca.chat.left": {
        "en": "left the game",
        "ru": "покинул игру"
    },
    "mca.chat.left.1": {
        "en": "disconnected",
        "ru": "покинул игру"
    },
    "mca.chat.not_allowed": {
        "en": "was not allowed to connect",
        "ru": "получил отказ во вход в игру"
    },
    "mca.chat.not_allowed.outdated": {
        "en": "Outdated client!",
        "ru": "устаревший клиент!"
    },
    "mca.chat.not_allowed.username": {
        "en": "Invalid username!",
        "ru": "некорректное имя игрока!",
    },
    "mca.chat.not_allowed.too_long": {
        "en": "Took too long to log in",
        "ru": "слишком долгая попытка аутентификации",
    },
    "mca.chat.advancement": {
        "en": "has made the advancement",
        "ru": "получил достижение"
    },
    "mca.chat.joined.first": {
        "en": "is joining for the first time",
        "ru": "присоединяется впервые"
    },
    "mca.chat.death.disappeared": {
        "en": "disappeared",
        "ru": "исчез"
    },
    "mca.chat.death.buried": {
        "en": "was buried alive",
        "ru": "погребён заживо"
    },
    "mca.chat.death.blaze": {
        "en": "went out in a blaze of glory",
        "ru": "поклялся пойти против ифрита"
    },
    "mca.chat.death.lava": {
        "en": "melted in the lava",
        "ru": "был расплавлен"
    },
    "mca.chat.death.fall": {
        "en": "splatted on the paving",
        "ru": "разбился вдребезги"
    },
    "mca.chat.death.fire": {
        "en": "was incinerated",
        "ru": "был сожжён"
    },
    "mca.chat.death.explosion": {
        "en": "was blown to smithereens",
        "ru": "был разнесён вдребезги"
    },
    "mca.chat.death.monster": {
        "en": "was eviscerated by a",
        "ru": "был убит"
    },
    "mca.chat.death.void": {
        "en": "fell into darkness",
        "ru": "упал в пустоту"
    },
    "mca.chat.tp.10": {
        "en": "has played for over 10 hours",
        "ru": "наиграл более 10-ти часов"
    },
    "mca.chat.tp.20": {
        "en": "has played for over 20 hours",
        "ru": "наиграл более 20-ти часов"
    },
    "mca.chat.tp.40": {
        "en": "has played for over 40 hours",
        "ru": "наиграл более 40-ти часов"
    },
    "mca.chat.tp.60": {
        "en": "has played for over 60 hours",
        "ru": "наиграл более 60-ти часов"
    },
    "mca.chat.tp.90": {
        "en": "has played for over 90 hours",
        "ru": "наиграл более 90 часов"
    },
    "mca.chat.vote": {
        "en": "voted at",
        "ru": "проголосовал на"
    },
    "mca.chat.registered": {
        "en": "just registered",
        "ru": "зарегистрировался"
    },
    "mca.chat.advancement.old": {
        "en": "earned an achievement",
        "ru": "получил достижение"
    },
    "mca.screenshot.chk1": {
        "en": "You need to select messages first.",
        "ru": "Для начала работы выберите нужные сообщения."
    },
    "mca.filter.only": {
        "en": "Show Selected Only",
        "ru": "Показать только выбранное"
    },
    "mca.filter.all": {
        "en": "Show All Messages",
        "ru": "Показать все сообщения"
    },
    "mca.copy.default": {
        "en": "Copy",
        "ru": "Скопировать"
    },
    "mca.copy.wiki": {
        "en": "Copy For Wiki",
        "ru": "Скопировать для вики"
    },
    "mca.copy.success": {
        "en": "Done!",
        "ru": "Скопировано!"
    },
    "mca.link.1": {
        "en": "Body is not provided",
        "ru": "Данные POST не были получены"
    },
    "mca.link.2": {
        "en": "Body is not a JSON array",
        "ru": "Полученные данные не являются массивом JSON"
    },
    "mca.link.3": {
        "en": "Element of the array is not a string",
        "ru": "Один из элементов массива не является строкой"
    },
    "mca.link.4": {
        "en": "Amount of elements exceed 500",
        "ru": "Количество элементов в массиве превышает 500"
    },
    "mca.link.5": {
        "en": "Unable to save data",
        "ru": "Не удалось сохранить данные"
    },
    "mca.link.6": {
        "en": "Unable to open file",
        "ru": "Не удалось открыть файл на запись"
    },
    "mca.link.unk": {
        "en": "Unknown error",
        "ru": "Случилась ошибка с неизвестной причиной"
    },
    "mca.link.done": {
        "en": "Link to selected messages:",
        "ru": "Ссылка на выделенные сообщения:"
    },
    "mca.link.done.outdated": {
        "en": "(outdated) Link to selected messages:",
        "ru": "(устаревшая) Ссылка на выделенные сообщения:"
    },
    "mca.link.copy": {
        "en": "Copy Link",
        "ru": "Скопировать"
    },
    "mca.link.read.1": {
        "en": "Link doesn't exist",
        "ru": "Запрашиваемая ссылка не существует"
    },
    "mca.link.error": {
        "en": "Error: ",
        "ru": "Ошибка: "
    },
    "mca.search.context": {
        "en": "Searching for page with this message...",
        "ru": "Поиск страницы с этим сообщением..."
    },
    "mca.search.context.not-found": {
        "en": "Not found",
        "ru": "Не найдено"
    }
}

function mcaTrSelectLanguage(lang = "") {
    lang = lang.toLocaleLowerCase();

    if (!MCA_VALID_LANGS.includes(lang)) {
        console.error(`invalid lang ${lang}. valid are: ${MCA_VALID_LANGS.toString()}`);
        return false;
    }

    MCA_LANGUAGE = lang;
    return true;
}

function mcaTrGet(str = "", ...args) {
    if (!mcaTrSelectLanguage(MCA_LANGUAGE)) return str;
    if (
        !Object.keys(MCA_LOOKUP).includes(str)
        ||
        !Object.keys(MCA_LOOKUP[str]).includes(MCA_LANGUAGE)
    ) {
        return str;
    }
    const s = MCA_LOOKUP[str][MCA_LANGUAGE];
    if (typeof s == "string") {
        return sprintf(s, args);
    }
    return s;
}
function mcaTrGetExt(lang = "", str = "", ...args) {
    if (
        !Object.keys(MCA_LOOKUP).includes(str)
        ||
        !Object.keys(MCA_LOOKUP[str]).includes(lang)
    ) {
        return str;
    }
    const s = MCA_LOOKUP[str][lang];
    if (typeof s == "string") {
        return sprintf(s, args);
    }
    return s;
}

function mcaTrGetEntries() {
    return Object.keys(MCA_LOOKUP);
}

function mcaTrGetLanguage() {
    return MCA_LANGUAGE;
} 

window.mcaTrGet = mcaTrGet;
window.mcaTrGetExt = mcaTrGetExt;
window.mcaTrGetEntries = mcaTrGetEntries;
window.mcaTrGetLanguage = mcaTrGetLanguage;