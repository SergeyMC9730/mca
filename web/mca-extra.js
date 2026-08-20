
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

"use strict";

function sprintf(format = "", ...args) {
    if (args.length == 0) return format;

    var str_d = format.split("$");
    var new_str = ""

    var i = 0;
    str_d.forEach(string_instance => {
        new_str += string_instance;
        if (i >= args.length) return;
        if (args[i] == null || args[i] == undefined || args[i].toString == undefined) {
            new_str += args[i]
        } else {
            new_str += args[i].toString();
        }
        i++;
    });
    
    return new_str;
}

function mcaIsMobile() {
    const userAgent = navigator.userAgent || navigator.vendor || window.opera;
    const mobileRegex = /Android|webOS|iPhone|iPad|iPod|BlackBerry|IEMobile|Opera Mini/i;

    return mobileRegex.test(userAgent);
}

window.sprintf = sprintf;
window.mcaIsMobile = mcaIsMobile;