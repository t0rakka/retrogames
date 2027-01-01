// The vocabulary at $2e groups synonyms by noun number. Bit 7 ends a
// spelling, zero ends a group, and $ff ends the dictionary.
const nouns = new Map();
const skip = new Set(('open old me myself self hiyo game back away can empty three '+
    'pair personal white silver plastic wooden hot german ice hand arms work burn '+
    'light roll gray right stand call type typing drink shit hardcase').split(' '));
let word = '', group = 1;
for (let i=story[14] | story[15]<<8; story[i]!==255; i++) {
    const byte = story[i];
    if (!byte) { group++; continue; }
    word += String.fromCharCode(byte & 127).toLowerCase();
    if (byte & 128) {
        // Groups 1–26 contain directions, prepositions and other grammar.
        if (group>=27 && !skip.has(word) && !nouns.has(word)) nouns.set(word,group);
        word = '';
    }
}

// Use one unambiguous parser word even when the prose uses a full name.
// In particular EXAMINE PERSONAL CHECK and EXAMINE CHECK parse differently.
const phrases = new Map();
for (const name of [
    'mavis brown','charlie lebock','iris spencer','boss farnham','rita sweeney',
    'fred mongo','jim shuman','bruce light','doctor lafferty','doris maglam',
    'milly parsons','dixie arms hotel'
]) phrases.set(name,name.split(' ')[0]);
for (const [i,name] of items.entries()) {
    const id = story[0x1d9d+i];
    const noun = name.split(' ').reverse().find(w=>nouns.get(w)===id);
    if (noun) phrases.set(name,noun);
}
phrases.set('window washer','washer');
phrases.set('filing cabinet','cabinet');
phrases.set('lower drawer','drawer');
phrases.set('hot dog','hotdog');
phrases.set('police station','station');
phrases.set('license plates','plates');

// Longest match first. Leave punctuation, spacing and original case intact.
const nounPattern = new RegExp('\\b('+
    [...phrases.keys()].sort((a,b)=>b.length-a.length).join('|')+
    '|[a-z]+)\\b','gi');

function nounParts(text) {
    return text.split(nounPattern).map(part=>{
        const spelling = part.toLowerCase();
        const noun = phrases.get(spelling) || spelling;
        return {text:part, noun:nouns.has(noun) ? noun : null};
    });
}

// Verb suggestions describe the kind of target. The original scripts decide
// whether a particular action works, without revealing puzzle outcomes.
const verbsByGroup = new Map();
function suggest(groups, ...verbs) {
    for (const id of groups) verbsByGroup.set(id,verbs);
}
suggest([49], 'Draw','Holster');
suggest([50,56], 'Light');
suggest([69,70,76,85,90,154,155,158,174], 'Open','Search');
suggest([53,55,57,58,61,62,63,66,67,91,92,105,109,110,116,127,163,164,172], 'Read');
suggest([64,171], 'Wear','Remove');
suggest([68], 'Dig');
suggest([77,103], 'Answer','Dial','Listen to');
suggest([78,80,82,95,106,121,122,123,128,142,148,162,175], 'Search');
suggest([83,87], 'Open','Close','Look through');
suggest([86,101], 'Move','Sit on');
suggest([89,149], 'Untie','Cut');
suggest([96], 'Open','Close');
suggest([112], 'Listen to');
suggest([117], 'Climb');
suggest([119,120,129], 'Feed','Pet');
suggest([130], 'Take');
suggest([132], 'Unlock');
suggest([135], 'Eat');
suggest([139,169], 'Drink');
suggest([173], 'Hail');

function nounActions(noun,game) {
    const id = nouns.get(noun);
    const verbs = ['Examine'];
    const person = (id>=27 && id<=48 && noun!=='station') ||
        [73,74,75,100,134,138].includes(id);
    if (person) verbs.push('Talk to','Follow');
    else verbs.push(...(verbsByGroup.get(id) || []));
    const item = story.subarray(0x1d9d,0x1d9d+items.length).indexOf(id);
    if (item>=0) {
        if (game.locationOf(item)===0) verbs.push('Use','Drop');
        else verbs.push('Take');
    }
    return verbs.map(verb=>({label:verb,command:verb+' '+noun}));
}
