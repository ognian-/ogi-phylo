# Extract the .cpp roots and production CMake tests, then follow all
# local includes under the public build's two fixed preprocessor defines.
# stdin enumerates eligible native regular files. Only reached files are emitted.
function fail(reason) {
    print "inventory: " reason > "/dev/stderr"
    exit 1
}
function local_path(path,    n, parts, depth, out, i) {
    if (path ~ /^\// || path ~ /[^a-zA-Z0-9._\/-]/) fail("unsafe include " path)
    n = split(path, parts, "/")
    for (i = 1; i <= n; i++) {
        if (parts[i] == "..") {
            if (!depth) fail("include leaves checkout: " path)
            depth--
        } else if (parts[i] != "." && parts[i] != "") {
            out[++depth] = parts[i]
        }
    }
    path = out[1]
    for (i = 2; i <= depth; i++) path = path "/" out[i]
    return path
}
function enqueue(file) {
    if (!(file in available)) fail("missing regular file " file)
    if (!(file in visited)) {
        visited[file] = 1
        pending[++last] = file
    }
}
function roots(path,    line, block, n, args, key, i, j, name, text, count, items, item) {
    while ((getline line < path) > 0) {
        sub(/#.*/, "", line)
        if (line ~ /[gG][lL][oO][bB](_RECURSE)?[[:space:]]/) fail("use explicit production sources")
        if (line ~ /^[[:space:]]*foreach[[:space:]]*\(/) {
            # The production tests use foreach(NAME IN ITEMS ...).
            block = line
            while (block !~ /\)/) {
                if ((getline line < path) <= 0) fail("unfinished CMake foreach")
                sub(/#.*/, "", line)
                block = block " " line
            }
            sub(/^[^(]*\(/, "", block)
            sub(/\).*/, "", block)
            n = split(block, args, /[[:space:]]+/)
            if (args[2] == "IN" && args[3] == "ITEMS") {
                key = args[1]
                count[key] = 0
                for (j = 4; j <= n; j++) if (args[j] != "")
                    items[key, ++count[key]] = args[j]
            }
            continue
        }
        n = split(line, args, /[[:space:]"()]+/)
        for (i = 1; i <= n; i++) {
            text = args[i]
            if (text !~ /\.cpp/ && text !~ /tests\/topology_certify\/production_.*\.cmake$/) continue
            sub(/^\$\{CMAKE_CURRENT_SOURCE_DIR\}\//, "", text)
            if (text !~ /^(src|tests|tools)\/.*\.cpp$/ && text !~ /^tests\/topology_certify\/production_.*\.cmake$/)
                fail("unrecognized compilation root " text)
            if (match(text, /\$\{[a-zA-Z_0-9]+\}/)) {
                name = substr(text, RSTART + 2, RLENGTH - 3)
                if (!count[name]) fail("unknown CMake list in " text)
                for (j = 1; j <= count[name]; j++) {
                    item = text
                    sub(/\$\{[a-zA-Z_0-9]+\}/, items[name, j], item)
                    enqueue(item)
                }
            } else enqueue(text)
        }
    }
    if (!last) fail("no native compilation roots in " path)
}
function includes(file,    dir, text, path, near, status, depth, branch, disabled, cond) {
    dir = file
    sub(/[^/]+$/, "", dir)
    depth = 0
    while ((status = getline text < file) > 0) {
        # Skip private-only headers. Keep both sides for unknown conditions.
        if (text ~ /^[[:space:]]*#[[:space:]]*if(n?def)?[[:space:]]/) {
            cond = text
            gsub(/[[:space:]]/, "", cond)
            depth++
            branch[depth] = 0
            if (cond ~ /^#(ifdef|ifdefined\()LARCH3_RESEARCH_CONTROLS\)?$/)
                branch[depth] = -1
            if (cond ~ /^#(ifndef|if!defined\()LARCH3_RESEARCH_CONTROLS\)?$/)
                branch[depth] = 1
            if (cond ~ /^#(ifndef|if!defined\()(LARCH3_PUBLIC_RELEASE|LARCH3_CHAIN_ONLY)\)?$/)
                branch[depth] = -1
            if (cond ~ /^#(ifdef|ifdefined\()(LARCH3_PUBLIC_RELEASE|LARCH3_CHAIN_ONLY)\)?$/)
                branch[depth] = 1
            disabled[depth] = disabled[depth-1] || branch[depth] == -1
        } else if (text ~ /^[[:space:]]*#[[:space:]]*else([[:space:]]|$)/) {
            disabled[depth] = disabled[depth-1] || branch[depth] == 1
        } else if (text ~ /^[[:space:]]*#[[:space:]]*elif[[:space:]]/) {
            disabled[depth] = disabled[depth-1] || branch[depth] == 1
        } else if (text ~ /^[[:space:]]*#[[:space:]]*endif([[:space:]]|$)/) {
            if (--depth < 0) fail("unexpected #endif in " file)
        }
        if (disabled[depth]) continue
        if (!sub(/^[[:space:]]*#[[:space:]]*include[[:space:]]*/, "", text)) continue
        if (text ~ /^<larch3\//) {
            path = substr(text, 2)
            sub(/>.*/, "", path)
            enqueue(local_path("include/" path))
        } else if (text ~ /^"/) {
            path = substr(text, 2)
            sub(/".*/, "", path)
            near = local_path(dir path)
            enqueue(near in available ? near : local_path("include/" path))
        } else if (text !~ /^<[^>]+>/) fail("nonliteral include in " file)
    }
    if (depth != 0) fail("unclosed preprocessor test in " file)
    if (status < 0) fail("cannot read " file)
    close(file)
}
{ available[$0] = 1 }
END {
    roots(config)
    for (current = 1; current <= last; current++) {
        file = pending[current]
        if (file !~ /\.cmake$/) includes(file)
        print file "\t" file
    }
}
