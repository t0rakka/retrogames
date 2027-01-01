// The story header points to zero-terminated spellings. A high bit on
// the first letter means the next spelling shares this noun number.
function readNouns(m) {
    const nouns = new Map();
    const skip = new Set(['all','everything','game','me','myself','off','can','right','left','forward','backwards','sick','pass','opening','room']);
    let group = 1;
    for (let i = m[0x4c0e] | m[0x4c0f] << 8; i < m.length && m[i] !== 255;) {
        const synonym = m[i] & 128;
        let word = '';
        while (i < m.length && m[i]) word += String.fromCharCode(m[i++] & 127);
        i++;
        word = word.toLowerCase();
        if (word.length > 1 && !skip.has(word)) nouns.set(word, group);
        if (!synonym) group++;
    }
    return nouns;
}

function nounActions(noun, id, m) {
    if (directions.includes(noun)) return ['Go'];
    const actions = ['Examine'];
    if ([26,27,30,42,80,86,89,90,101].includes(id)) actions.push('Go');
    if ([32,70,96].includes(id)) actions.push('Open','Close');
    if ([7,16,21,22,23,31,52,105].includes(id)) actions.push('Read');
    if ([38,46,48,54,58,61,76,87].includes(id)) actions.push('Talk to');
    // Item noun IDs and positions are separate tables. Zero means carried.
    const items = m.subarray(0x58be, 0x58be + m[0x4c12]);
    if (items.includes(id)) {
        const held = items.some((n,i) => n === id && m[0x3b44 + 2*i] === 0);
        if (held) actions.push('Use','Drop');
        else actions.push('Take');
    }
    return actions;
}
