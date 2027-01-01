# Kammottava RÖYHTÄISIJÄ!

On elokuun viimeinen ilta. Metsästä kuuluu röhinää. Saatko Röyhtäisijän kiinni?

Avaa [index.html](index.html) selaimessa. Vaihda kieltä yläreunan lipuista.
Liiku kompassilla tai kirjoita esimerkiksi `mene eteiseen`, `itä` tai `l`.
Napsauta kuvassa näkyvää esinettä tai sen nimeä. Voit myös kirjoittaa
käskyjä. Ohjeet saat komennolla
`apua`. Uusi peli alkaa pihalta. Selaimen päivitys aloittaa pelin alusta.

## The Dreadful Belcher!

Open [index.html](index.html) directly in a modern browser. Choose the UK flag
for English at any time. Click objects in the scene or their names to open
the action menu. Type `help` for controls. Compass
shortcuts follow the current language. Reloading starts a new game.

## Development

The game runs offline with no build step. Artwork and sound effects live in
`data/`. Once published, restore them with
`zippy pull --game kammottava-royhtaisija` from the checkout root.

Run `deno run --allow-read=. test.mjs` or `node test.mjs` in this directory.
The tests contain spoilers for the puzzles and endings.
