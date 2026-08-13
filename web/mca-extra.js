export function sprintf(format = "", ...args) {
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