#!/usr/bin/env zx
/*
  Flashe une carte avec le prochain nom de device_names.txt.

    ./scripts/upload.mjs                      (depuis n'importe quel dossier)
    ./scripts/upload.mjs --port /dev/cu.usbserial-0001
    ./scripts/upload.mjs --erase              efface aussi la mémoire de la carte
                                              (réglages WiFi, /burn) avant l'upload
    ./scripts/upload.mjs --name Brinnig       reflashe une carte sous ce nom, sans
                                              toucher à device_names.txt ni à flashed.csv
                                              (pendant le développement)

  1. Prend le premier nom de device_names.txt (sans le retirer encore).
  2. Écrit src/DeviceName.h (ignoré par git) : SSID = le nom,
     hostname = le nom simplifié ("Téngkōng" -> tengkong.local).
  3. Lance l'upload PlatformIO.
  4. Seulement si l'upload réussit : retire le nom de la liste et note
     nom, hostname, adresse MAC et date dans flashed.csv.
  Dans tous les cas, src/DeviceName.h est supprimé à la fin : un build
  ordinaire reprend les noms par défaut.

  Aucun fichier suivi par git n'est modifié avant la fin d'un upload réussi.
*/

import { fileURLToPath } from 'node:url'

const here       = path.dirname(fileURLToPath(import.meta.url))
const root       = path.resolve(here, '..')
const namesFile  = path.join(here, 'device_names.txt')
const logFile    = path.join(here, 'flashed.csv')
const headerFile = path.join(root, 'src', 'DeviceName.h')

// "Téngkōng" -> "tengkong", "Bollock dagger" -> "bollock-dagger"
const toHostname = (name) => name
  .normalize('NFD').replace(/[̀-ͯ]/g, '')   // retire les accents
  .toLowerCase()
  .replace(/[^a-z0-9]+/g, '-')
  .replace(/^-+|-+$/g, '')
  .slice(0, 32)

const fail = (message) => {
  console.error(chalk.red(`✗ ${message}`))
  process.exit(1)
}

// --- 1. le nom : --name, sinon le premier de la liste ---
// String() : "--name 42" est lu comme un nombre par zx
const fixedName = argv.name !== undefined && argv.name !== true ? String(argv.name).trim() : ''
if (argv.name !== undefined && !fixedName) fail('--name demande un nom, par exemple --name Brinnig')

const names = fixedName ? [] : (await fs.readFile(namesFile, 'utf8'))
  .split('\n').map((line) => line.trim()).filter(Boolean)
if (!fixedName && names.length === 0) fail(`plus aucun nom dans ${path.relative(root, namesFile)}`)

const name = fixedName || names[0]
const hostname = toHostname(name)
if (Buffer.byteLength(name, 'utf8') > 32) fail(`"${name}" fait plus de 32 octets : trop long pour un nom WiFi.` + (fixedName ? '' : ' Raccourcis-le dans device_names.txt.'))
if (!hostname) fail(`"${name}" ne donne aucun hostname utilisable (lettres latines ou chiffres nécessaires).`)

if (fixedName) {
  console.log(chalk.bold(`Carte : ${name}`) + chalk.gray(`  (${hostname}.local, --name : liste et flashed.csv inchangés)`))
} else {
  const left = names.length - 1
  console.log(chalk.bold(`Carte : ${name}`) + chalk.gray(`  (${hostname}.local, ${left} nom${left > 1 ? 's' : ''} restant${left > 1 ? 's' : ''} ensuite)`))
}

// --- 2. le nom, pour cette compilation seulement ---
await fs.writeFile(headerFile,
  '// Généré par scripts/upload.mjs : ne pas modifier, ne pas commiter.\n' +
  `#define DEVICE_NAME ${JSON.stringify(name)}\n` +
  `#define DEVICE_HOSTNAME ${JSON.stringify(hostname)}\n`)

const port = argv.port ? ['--upload-port', argv.port] : []
let mac = ''

// Lance PlatformIO en affichant sa sortie au fur et à mesure.
// quiet() : zx n'affiche rien lui-même (sinon les erreurs apparaissent deux fois).
// nothrow() : un échec renvoie son code de retour au lieu de lever une exception.
const pio = async (target) => {
  const run = $`platformio run --target ${target} --project-dir ${root} ${port}`.quiet().nothrow()
  run.stderr.pipe(process.stderr)
  for await (const chunk of run.stdout) {
    process.stdout.write(chunk)
    const found = String(chunk).match(/MAC:\s*([0-9a-f]{2}(?::[0-9a-f]{2}){5})/i)
    if (found) mac = found[1].toLowerCase()
  }
  return (await run).exitCode === 0
}

let uploaded = false
try {
  uploaded = (!argv.erase || await pio('erase')) && await pio('upload')
} finally {
  await fs.remove(headerFile)   // avant tout process.exit(), qui sauterait le finally
}
if (!uploaded) fail(fixedName ? 'upload raté.' : `upload raté : "${name}" reste en tête de la liste pour le prochain essai.`)

// --- 4. l'upload a réussi : on consomme le nom et on garde une trace ---
// (sauf avec --name : un reflash de développement ne compte pas)
if (fixedName) {
  console.log(chalk.green(`✓ ${name} flashée`) + chalk.gray(`  ${hostname}.local${mac ? `  MAC ${mac}` : ''}`))
  process.exit(0)
}
await fs.writeFile(namesFile, names.slice(1).join('\n') + (names.length > 1 ? '\n' : ''))
if (!(await fs.pathExists(logFile))) await fs.writeFile(logFile, 'name,hostname,mac,date\n')
const csv = (value) => /[",\n]/.test(value) ? `"${value.replace(/"/g, '""')}"` : value
await fs.appendFile(logFile, [name, hostname, mac, new Date().toISOString()].map(csv).join(',') + '\n')

console.log(chalk.green(`✓ ${name} flashée`) + chalk.gray(`  ${hostname}.local${mac ? `  MAC ${mac}` : ''}`))
if (!argv.erase) {
  console.log(chalk.gray(`  Si la carte avait déjà un SSID réglé par OSC, elle le garde : relancer avec --erase pour repartir de zéro.`))
}
