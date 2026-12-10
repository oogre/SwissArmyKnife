/*
  SwissArmyKnife – module Chataigne

  Ce script fait trois choses :
    - les commandes (Setup, DC Motor Speed, LCD Print…) : une fonction par
      commande, appelée par Chataigne avec les paramètres de la commande ;
    - le panneau « Components » : pour chaque composant créé sur la carte,
      ses réglages et ses boutons, générés à partir de la table TYPES ;
    - les valeurs : tout ce que la carte envoie (potentiomètre, distance,
      tag RFID…) apparaît dans Values, utilisable dans les mappings.

  Moteur JavaScript de Chataigne (JUCE) : pas de let/const, pas de
  fonctions fléchées, pas de for…in, pas de switch, pas de try/catch.

  TYPES doit connaître chaque composant du firmware et chacune de ses
  commandes : test/native/test_core.cpp le vérifie (test_chataigne_module).
  En ajoutant un composant au firmware, ajoutez-le ici et dans module.json.

  Contrôles d'un composant (champ controls) :
    k: "param"   entier réglable, relu sur la carte à la création   (/type/n/a [v])
    k: "bparam"  idem, case à cocher (0|1)
    k: "int"     entier envoyé à chaque changement, mis à jour par /status
    k: "bool"    case à cocher envoyée à chaque changement (0|1)
    k: "enum"    liste envoyée à chaque changement
    k: "trigger" bouton : envoie /type/n/a avec fixed puis args
    k: "local"   valeur qui reste dans Chataigne (argument d'un bouton) :
                 kind "int" (défaut), "string" ou "color"
    args : noms d'autres contrôles du même composant envoyés en plus
           (une couleur donne R, G, B, et la luminosité si alpha < 1)
    nofb : la réponse /status n'est pas la valeur (ex. LCD : 1 = écran présent)
  Tous les composants ont en plus Debug ; les capteurs (sensor: true)
  ont Delay, Active et Strob.

  Envoi fiable (sendReliable) : les réglages (réseau, wait, relecture des
  paramètres…) partent un par un. Chacun attend sa réponse (/status ou
  /error) avant le suivant, et il est renvoyé après RETRY_DELAY s sans
  réponse (UDP peut perdre un paquet, et la carte ne garde que quelques
  paquets en attente). Les commandes temps réel (vitesse, position,
  couleur…) partent directement : c'est la dernière valeur qui compte.

  Valeurs (champ values) : [nom, "int"|"float"|"bool"|"string", statusDe]
    sans statusDe : arguments de /type/n, dans l'ordre
    statusDe "x"  : argument de /type/n/x/status ; "*" : n'importe quel /status
  sub : valeurs de /type/n/<sous-adresse> (ex. MPU9250)
  skip : commandes du firmware sans équivalent ici (blob : Chataigne ne sait
         pas en envoyer depuis un script)
*/

// TYPES-BEGIN (lu par test/native/test_core.cpp)
var TYPES = [
  { type: "potentiometer", label: "Potentiometer", sensor: true,
    values: [["Value", "int"]] },
  { type: "input", label: "Input", sensor: true,
    values: [["Value", "bool"]] },
  { type: "input_pullup", label: "Input Pullup", sensor: true,
    values: [["Value", "bool"]] },
  { type: "polyButton", label: "PolyButton", sensor: true,
    values: [["Value", "string"]],
    controls: [
      { n: "Pin To Add", k: "local", def: 0 },
      { n: "Add Pin", k: "trigger", a: "add", args: ["Pin To Add"] }
    ] },
  { type: "encoder", label: "Encoder", sensor: true,
    values: [["Position", "int"]],
    controls: [
      { n: "Reset", k: "trigger", a: "reset" }
    ] },
  { type: "touch", label: "Touch", sensor: true,
    values: [["Value", "int"]] },
  { type: "dist", label: "Distance", sensor: true,
    values: [["Distance", "float"]] },
  { type: "tempHumidity", label: "Temp Humidity", sensor: true,
    values: [["Temperature", "float"], ["Humidity", "float"]] },
  { type: "heartBeat", label: "Heart Beat", sensor: true,
    values: [["BPM", "int"]] },
  { type: "accel", label: "Accelerometer", sensor: true,
    values: [["X", "float"], ["Y", "float"], ["Z", "float"]] },
  { type: "mpu9250", label: "MPU9250", sensor: true,
    sub: [
      ["temperature", [["Temperature", "float"]]],
      ["gyroscope", [["Gyro X", "float"], ["Gyro Y", "float"], ["Gyro Z", "float"]]],
      ["accelerometer", [["Accel X", "float"], ["Accel Y", "float"], ["Accel Z", "float"]]]
    ] },
  { type: "rfid", label: "RFID",
    values: [["Tag", "string"]],
    controls: [
      { n: "Active", k: "bparam", a: "active" },
      { n: "Timeout", k: "param", a: "timeout", min: 0, max: 60000 }
    ] },
  { type: "serial", label: "Serial",
    values: [["Line", "string"]],
    controls: [
      { n: "Active", k: "bparam", a: "active" },
      { n: "Text", k: "local", kind: "string" },
      { n: "Print", k: "trigger", a: "print", args: ["Text"] },
      { n: "Print Line", k: "trigger", a: "println", args: ["Text"] }
    ] },
  { type: "output", label: "Output",
    controls: [
      { n: "Value", k: "bool", a: "run" }
    ] },
  { type: "PWM", label: "PWM",
    controls: [
      { n: "Value", k: "int", a: "run", min: 0, max: 255 }
    ] },
  { type: "tone", label: "Tone",
    controls: [
      { n: "Frequency", k: "int", a: "freq", min: 0, max: 20000 }
    ] },
  { type: "servo", label: "Servo",
    controls: [
      { n: "Position", k: "int", a: "pos", min: 0, max: 180 }
    ] },
  { type: "DCmotor", label: "DC Motor",
    controls: [
      { n: "Speed", k: "int", a: "speed", min: 0, max: 100 },
      { n: "Direction", k: "enum", a: "dir", opts: [["Stop", 0], ["Forward", 1], ["Backward", -1]] },
      { n: "Frequency", k: "param", a: "freq", min: 100, max: 40000 }
    ] },
  { type: "stepper", label: "Stepper",
    values: [["Move", "int", "dist"]],
    controls: [
      { n: "Speed", k: "param", a: "speed", min: 0, max: 100 },
      { n: "Steps", k: "local", def: 48 },
      { n: "Move", k: "trigger", a: "dist", args: ["Steps"] },
      { n: "Stop", k: "trigger", a: "dist", fixed: [0] }
    ] },
  { type: "strip", label: "LED Strip",
    skip: ["pixels"],
    controls: [
      { n: "Brightness", k: "param", a: "brightness", min: 0, max: 255 },
      { n: "LED", k: "local", def: 0 },
      { n: "Color", k: "local", kind: "color" },
      { n: "Set LED", k: "trigger", a: "run", args: ["LED", "Color"] },
      { n: "Fill", k: "trigger", a: "fill", args: ["Color"] },
      { n: "Clear", k: "trigger", a: "clear" }
    ] },
  { type: "LCD", label: "LCD",
    values: [["Connected", "bool", "*"]],
    controls: [
      { n: "Text", k: "local", kind: "string" },
      { n: "Column", k: "local", def: 0 },
      { n: "Row", k: "local", def: 0 },
      { n: "Print", k: "trigger", a: "print", args: ["Text"] },
      { n: "Set Cursor", k: "trigger", a: "setCursor", args: ["Column", "Row"] },
      { n: "Clear", k: "trigger", a: "clear" },
      { n: "Clear Row", k: "trigger", a: "clear", args: ["Row"] },
      { n: "Home", k: "trigger", a: "home" },
      { n: "Progress Bar", k: "int", a: "drawProgressBar", min: 0, max: 100, args: ["Row"], nofb: true },
      { n: "Display", k: "bool", a: "display", def: true, nofb: true },
      { n: "Backlight", k: "bool", a: "backlight", def: true, nofb: true },
      { n: "Cursor", k: "bool", a: "cursor", nofb: true },
      { n: "Blink", k: "bool", a: "blink", nofb: true },
      { n: "Right To Left", k: "bool", a: "textDir", nofb: true },
      { n: "Autoscroll", k: "bool", a: "autoscroll", nofb: true },
      { n: "Check Connection", k: "trigger", a: "isConnected" }
    ] },
  { type: "display", label: "OLED",
    skip: ["run"] }
];
// TYPES-END

var SENSOR_CONTROLS = [
  { n: "Delay", k: "param", a: "delay", min: 0, max: 60000 },
  { n: "Active", k: "bparam", a: "active" },
  { n: "Strob", k: "bparam", a: "strob" }
];
var DEBUG_CONTROL = { n: "Debug", k: "bparam", a: "debug" };

var devices = {};     // "type/n" -> composant connu
var bindings = {};    // adresse Chataigne d'un contrôle -> { dev, ctl }
var feedback = {};    // "/type/n/a" -> { p, kind } à mettre à jour par /status
var silent = 0;       // > 0 : changement venu de la carte, ne pas le renvoyer
var componentsCC;     // Parameters > Components

var RETRY_DELAY = 0.3;  // s sans réponse avant de renvoyer
var MAX_TRIES = 3;
var queue = [];         // envois fiables en attente : { address, list, tries, sentAt }
var pending;            // celui qui attend sa réponse

/* ---------- outils ---------- */

// Le firmware n'accepte que des entiers 'i' : on force le type OSC.
function I(v) { return { type: "int", value: Math.round(v) }; }
function B(v) { return I(v ? 1 : 0); }

function findType(type) {
  for (var i = 0; i < TYPES.length; i++) if (TYPES[i].type == type) return TYPES[i];
  return undefined;
}

function isNumber(s) {
  if (s == undefined || s.length == 0) return false;
  for (var i = 0; i < s.length; i++) {
    var c = s.charCodeAt(i);
    if (c < 48 || c > 57) return false;
  }
  return true;
}

// Type d'un contrôle : "bool", "int", "enum", "string", "color" ou "trigger".
// (typeof ne distingue pas les booléens dans le moteur de Chataigne)
function kindOf(ctl) {
  if (ctl.k == "bparam" || ctl.k == "bool") return "bool";
  if (ctl.k == "enum" || ctl.k == "trigger") return ctl.k;
  if (ctl.k == "local" && ctl.kind != undefined) return ctl.kind;
  return "int";
}

function append(list, more) {
  for (var i = 0; i < more.length; i++) list.push(more[i]);
}

function splitPath(address) {
  var raw = address.split("/");
  var parts = [];
  for (var i = 0; i < raw.length; i++) if (raw[i].length > 0) parts.push(raw[i]);
  return parts;
}

function path(type, index) { return "/" + type + "/" + index; }

// Envoie address avec une liste d'arguments déjà typés (I(), chaînes).
function sendList(address, list) {
  var n = list.length;
  if (n == 0) local.send(address);
  else if (n == 1) local.send(address, list[0]);
  else if (n == 2) local.send(address, list[0], list[1]);
  else if (n == 3) local.send(address, list[0], list[1], list[2]);
  else if (n == 4) local.send(address, list[0], list[1], list[2], list[3]);
  else if (n == 5) local.send(address, list[0], list[1], list[2], list[3], list[4]);
  else local.send(address, list[0], list[1], list[2], list[3], list[4], list[5]);
}

/* ---------- envoi fiable : un message à la fois, avec accusé de réception ---------- */

function sendReliable(address, list) {
  queue.push({ address: address, list: list != undefined ? list : [], tries: 0, sentAt: 0 });
  pump();
}

function pump() {
  if (pending != undefined || queue.length == 0) return;
  pending = queue[0];
  queue.splice(0, 1);
  transmit();
}

function transmit() {
  pending.tries++;
  pending.sentAt = util.getTime();
  sendList(pending.address, pending.list);
}

// Réponse de la carte : /<adresse>/status, ou /error "<adresse ou composant> : …"
function acknowledge(address, errorText) {
  if (pending == undefined) return;
  var ok = false;
  if (errorText != undefined) {
    var cut = errorText.indexOf(" : ");
    var about = cut > 0 ? errorText.substring(0, cut) : errorText;
    ok = pending.address.indexOf(about) == 0;
  } else ok = address == pending.address + "/status";
  if (!ok) return;
  pending = undefined;
  pump();
}

function clearQueue() {
  queue = [];
  pending = undefined;
}

function update() {
  if (pending == undefined) return;
  if (util.getTime() - pending.sentAt < RETRY_DELAY) return;
  if (pending.tries < MAX_TRIES) { transmit(); return; }
  script.logWarning("SwissArmyKnife : no answer to " + pending.address + " (board unreachable ?)");
  // la carte ne répond plus : inutile d'insister sur le reste
  clearQueue();
}

// Couleur Chataigne [r, g, b, a] (0..1) -> R, G, B (0..255), plus LUM si a < 1.
function pushColor(list, c) {
  list.push(I(c[0] * 255));
  list.push(I(c[1] * 255));
  list.push(I(c[2] * 255));
  if (c.length > 3 && c[3] < 0.999) list.push(I(c[3] * 255));
}

function pushValue(list, kind, v) {
  if (kind == "string") list.push(v);
  else if (kind == "bool") list.push(B(v));
  else if (kind == "color") pushColor(list, v);
  else list.push(I(v));
}

// Valeur reçue de la carte (entier, flottant ou texte) -> paramètre Chataigne.
function setParam(param, kind, v) {
  if (kind == "enum") param.setData(v);
  else if (kind == "bool") param.set(v == 1);
  else param.set(v);
}

function setSilently(param, kind, v) {
  silent++;
  setParam(param, kind, v);
  silent--;
}

/* ---------- composants : panneau et valeurs ---------- */

function componentName(spec, index) { return spec.label + " " + index; }

function addControl(dev, ctl) {
  var c = dev.panel;
  var p;
  var k = ctl.k;
  var desc = ctl.a != undefined ? path(dev.spec.type, dev.index) + "/" + ctl.a : "local value";
  if (k == "trigger") p = c.addTrigger(ctl.n, desc);
  else if (k == "bparam" || k == "bool") p = c.addBoolParameter(ctl.n, desc, ctl.def == true);
  else if (k == "enum") {
    p = c.addEnumParameter(ctl.n, desc);
    for (var i = 0; i < ctl.opts.length; i++) p.addOption(ctl.opts[i][0], ctl.opts[i][1]);
  }
  else if (k == "local" && ctl.kind == "string") p = c.addStringParameter(ctl.n, desc, "");
  else if (k == "local" && ctl.kind == "color") p = c.addColorParameter(ctl.n, desc, [1, 1, 1, 1]);
  else {
    var def = ctl.def != undefined ? ctl.def : (ctl.min != undefined ? ctl.min : 0);
    if (ctl.min != undefined) p = c.addIntParameter(ctl.n, desc, def, ctl.min, ctl.max);
    else p = c.addIntParameter(ctl.n, desc, def);
  }
  dev.params[ctl.n] = p;
  dev.ctls[ctl.n] = ctl;
  if (k == "local") return;
  bindings[p.getControlAddress()] = { dev: dev, ctl: ctl };
  if (k != "trigger" && ctl.nofb != true) feedback[path(dev.spec.type, dev.index) + "/" + ctl.a] = { p: p, kind: kindOf(ctl) };
}

function addValues(dev, suffix, list) {
  var params = [];
  for (var i = 0; i < list.length; i++) {
    var name = list[i][0], kind = list[i][1], statusOf = list[i][2];
    var p;
    if (kind == "float") p = dev.values.addFloatParameter(name, name, 0);
    else if (kind == "bool") p = dev.values.addBoolParameter(name, name, false);
    else if (kind == "string") p = dev.values.addStringParameter(name, name, "");
    else p = dev.values.addIntParameter(name, name, 0);
    p.setAttribute("readonly", true);
    if (statusOf != undefined) dev.statusValues.push({ of: statusOf, p: p, kind: kind });
    else params.push({ p: p, kind: kind });
  }
  dev.valueParams[suffix] = params;
}

function ensureComponent(spec, index) {
  var key = spec.type + "/" + index;
  if (devices[key] != undefined) return devices[key];

  var name = componentName(spec, index);
  var dev = { spec: spec, index: index, params: {}, ctls: {}, valueParams: {}, statusValues: [] };
  dev.panel = componentsCC.addContainer(name);
  dev.values = local.values.addContainer(name);
  devices[key] = dev;

  var i;
  addControl(dev, DEBUG_CONTROL);
  if (spec.sensor == true) for (i = 0; i < SENSOR_CONTROLS.length; i++) addControl(dev, SENSOR_CONTROLS[i]);
  if (spec.controls != undefined) for (i = 0; i < spec.controls.length; i++) addControl(dev, spec.controls[i]);
  if (spec.values != undefined) addValues(dev, "", spec.values);
  if (spec.sub != undefined) for (i = 0; i < spec.sub.length; i++) addValues(dev, spec.sub[i][0], spec.sub[i][1]);

  // Relit les réglages actuels : sans argument, la carte répond /status.
  var all = [DEBUG_CONTROL];
  if (spec.sensor == true) append(all, SENSOR_CONTROLS);
  if (spec.controls != undefined) append(all, spec.controls);
  for (i = 0; i < all.length; i++) {
    if (all[i].k == "param" || all[i].k == "bparam") sendReliable(path(spec.type, index) + "/" + all[i].a);
  }
  return dev;
}

function clearComponents() {
  var containers = local.values.getContainers();
  for (var i = 0; i < containers.length; i++) local.values.removeContainer(containers[i].name);
  local.parameters.removeContainer("Components");
  componentsCC = local.parameters.addContainer("Components");
  devices = {};
  bindings = {};
  feedback = {};
  clearQueue();
}

// Un contrôle du panneau a changé : envoie la commande correspondante.
function runControl(dev, ctl, param) {
  var list = [];
  var i;
  if (ctl.fixed != undefined) for (i = 0; i < ctl.fixed.length; i++) list.push(I(ctl.fixed[i]));
  if (ctl.k != "trigger") pushValue(list, kindOf(ctl), param.get());
  if (ctl.args != undefined) {
    for (i = 0; i < ctl.args.length; i++) {
      var name = ctl.args[i];
      pushValue(list, kindOf(dev.ctls[name]), dev.params[name].get());
    }
  }
  sendList(path(dev.spec.type, dev.index) + "/" + ctl.a, list);
}

/* ---------- Chataigne ---------- */

function init() {
  script.setUpdateRate(20);
  local.values.addStringParameter("Last Error", "dernier /error reçu", "").setAttribute("readonly", true);
  clearComponents();
  local.send("/describe");
}

function moduleParameterChanged(param) {
  if (silent > 0) return;
  var parent = param.getParent();
  var group = parent != undefined ? parent.name : "";

  if (group == "system") {
    if (param.name == "burn") local.send("/burn");
    else if (param.name == "restart") local.send("/restart");
    else if (param.name == "refreshComponents") { clearComponents(); local.send("/describe"); }
    else if (param.name == "clearSavedComponents") local.send("/clear");
    else if (param.name == "resetAllSettings") local.send("/reset");
    else if (param.name == "debugAll") {
      local.send("/setup/debug", B(param.get()));
      // la carte ne renvoie pas l'état de chaque composant : on le relit
      clearComponents();
      local.send("/describe");
    }
    else if (param.name == "wait") sendReliable("/setup/wait", [I(param.get())]);
    return;
  }
  if (group == "network" && param.name == "sendToBoard") { sendNetwork(); return; }
  if (group == "addComponent" && param.name == "create") { createFromPanel(); return; }

  var b = bindings[param.getControlAddress()];
  if (b != undefined) runControl(b.dev, b.ctl, param);
}

function oscEvent(address, args) {
  var parts = splitPath(address);
  if (parts.length == 0) return;
  var head = parts[0];

  if (address.length > 7 && address.substring(address.length - 7, address.length) == "/status") acknowledge(address);

  if (head == "error") {
    var text = args.length > 0 ? args[0] : "";
    acknowledge(address, text);
    local.values.lastError.set(text);
    script.logWarning("SwissArmyKnife : " + text);
    return;
  }
  if (head == "describe") {
    if (parts.length == 2 && parts[1] == "device" && args.length >= 2) {
      var dspec = findType(args[0]);
      if (dspec != undefined) ensureComponent(dspec, args[1]);
      else script.logWarning("SwissArmyKnife : component \"" + args[0] + "\" unknown to this Chataigne module, update it");
    }
    return;
  }
  if (head == "burn") { script.log("SwissArmyKnife : " + args[0] + " component(s) saved"); return; }
  if (head == "setup") {
    if (parts.length == 3 && parts[2] == "status" && args.length > 0) {
      if (parts[1] == "wait") setSilently(local.parameters.system.wait, "int", args[0]);
      else if (parts[1] == "debug") setSilently(local.parameters.system.debugAll, "bool", args[0]);
      else script.log("SwissArmyKnife : /setup/" + parts[1] + " accepted (applied at next restart)");
    }
    return;
  }

  var spec = findType(head);
  if (spec == undefined || parts.length < 2 || !isNumber(parts[1])) return;
  var dev = ensureComponent(spec, parseInt(parts[1]));

  if (parts.length == 2) { setValues(dev.valueParams[""], args); return; }
  if (parts.length == 3) {
    if (parts[2] != "status") setValues(dev.valueParams[parts[2]], args);
    return;
  }
  if (parts.length == 4 && parts[3] == "status" && args.length > 0) {
    var fb = feedback[path(spec.type, dev.index) + "/" + parts[2]];
    if (fb != undefined) setSilently(fb.p, fb.kind, args[0]);
    for (var i = 0; i < dev.statusValues.length; i++) {
      var sv = dev.statusValues[i];
      if (sv.of == "*" || sv.of == parts[2]) setParam(sv.p, sv.kind, args[0]);
    }
  }
}

function setValues(params, args) {
  if (params == undefined) return;
  for (var i = 0; i < params.length && i < args.length; i++) setParam(params[i].p, params[i].kind, args[i]);
}

/* ---------- réglages réseau et création depuis le panneau ---------- */

function parseIP(text) {
  var parts = text.split(".");
  if (parts.length != 4) return undefined;
  var ip = [];
  for (var i = 0; i < 4; i++) {
    if (!isNumber(parts[i])) return undefined;
    var v = parseInt(parts[i]);
    if (v > 255) return undefined;
    ip.push(I(v));
  }
  return ip;
}

function sendIP(address, text) {
  var ip = parseIP(text);
  if (ip == undefined) { script.logWarning("SwissArmyKnife : " + address + " : \"" + text + "\" is not an IP address (ex. 192.168.4.1)"); return; }
  sendReliable(address, ip);
}

function sendNetwork() {
  var n = local.parameters.network;
  if (n.ssid.get().length > 0) sendReliable("/setup/SSID", [n.ssid.get()]);
  if (n.password.get().length > 0 || n.openNetwork.get()) sendReliable("/setup/PWD", [n.openNetwork.get() ? "" : n.password.get()]);
  if (n.hostname.get().length > 0) sendReliable("/setup/hostname", [n.hostname.get()]);
  sendReliable("/setup/conType", [I(n.connection.get())]);
  sendReliable("/setup/inPort", [I(n.boardInputPort.get())]);
  sendReliable("/setup/outPort", [I(n.boardOutputPort.get())]);
  sendIP("/setup/outIP", n.outputIP.get());
  sendIP("/setup/localIP", n.boardIP.get());
  sendIP("/setup/gateway", n.gateway.get());
  sendIP("/setup/subnet", n.subnet.get());
  script.log("SwissArmyKnife : sending network settings, restart the board to apply them (System > Restart)");
}

function createFromPanel() {
  var a = local.parameters.addComponent;
  var words = a.arguments.get().split(" ");
  var list = [];
  for (var i = 0; i < words.length; i++) {
    if (words[i].length == 0) continue;
    if (!isNumber(words[i])) { script.logWarning("SwissArmyKnife : arguments must be numbers separated by spaces, got \"" + words[i] + "\""); return; }
    list.push(I(parseInt(words[i])));
  }
  sendList("/setup/" + a.type.get(), list);
}

/* ---------- commandes (module.json) ---------- */

// System
function sysBurn() { local.send("/burn"); }
function sysRestart() { local.send("/restart"); }
function sysDescribe() { clearComponents(); local.send("/describe"); }
function sysDebug(on) { local.send("/setup/debug", B(on)); }
function sysWait(ms) { local.send("/setup/wait", I(ms)); }
function sysClear() { local.send("/clear"); }
function sysReset() { local.send("/reset"); }

// Setup
function setupPotentiometer(pin) { local.send("/setup/potentiometer", I(pin)); }
function setupInput(pin) { local.send("/setup/input", I(pin)); }
function setupInputPullup(pin) { local.send("/setup/input_pullup", I(pin)); }
function setupOutput(pin) { local.send("/setup/output", I(pin)); }
function setupPolyButton() { local.send("/setup/polyButton"); }
function setupEncoder(dt, clk) { local.send("/setup/encoder", I(dt), I(clk)); }
function setupTouch(pin) { local.send("/setup/touch", I(pin)); }
function setupDist(trig, echo) { local.send("/setup/dist", I(trig), I(echo)); }
function setupTempHumidity(pin, model) { local.send("/setup/tempHumidity", I(pin), I(model)); }
function setupRfid(rx) { local.send("/setup/rfid", I(rx)); }
function setupSerial(rx, baud, tx) {
  if (tx >= 0) local.send("/setup/serial", I(rx), I(baud), I(tx));
  else local.send("/setup/serial", I(rx), I(baud));
}
function setupPwm(pin) { local.send("/setup/PWM", I(pin)); }
function setupTone(pin) { local.send("/setup/tone", I(pin)); }
function setupServo(pin) { local.send("/setup/servo", I(pin)); }
function setupDcMotor3(a, b, speedPin) { local.send("/setup/DCmotor", I(a), I(b), I(speedPin)); }
function setupDcMotor2(in1, in2) { local.send("/setup/DCmotor", I(in1), I(in2)); }
function setupStepper2(dir, step) { local.send("/setup/stepper", I(dir), I(step)); }
function setupStepper4(a, b, c, d) { local.send("/setup/stepper", I(a), I(b), I(c), I(d)); }
function setupStrip(pin, count) { local.send("/setup/strip", I(pin), I(count)); }
function setupLcd(address, columns, rows) { local.send("/setup/LCD", I(address), I(columns), I(rows)); }
function setupOled(address) { local.send("/setup/display", I(address)); }
function setupMpu9250(address) { local.send("/setup/mpu9250", I(address)); }
function setupAccel() { local.send("/setup/accel"); }
function setupHeartBeat() { local.send("/setup/heartBeat"); }

// Tous les composants / capteurs
function cmdDebug(type, id, on) { local.send(path(type, id) + "/debug", B(on)); }
function cmdDelay(type, id, ms) { local.send(path(type, id) + "/delay", I(ms)); }
function cmdActive(type, id, on) { local.send(path(type, id) + "/active", B(on)); }
function cmdStrob(type, id, on) { local.send(path(type, id) + "/strob", B(on)); }

// Actionneurs
function outputSet(id, on) { local.send(path("output", id) + "/run", B(on)); }
function pwmSet(id, value) { local.send(path("PWM", id) + "/run", I(value)); }
function toneFrequency(id, hz) { local.send(path("tone", id) + "/freq", I(hz)); }
function servoPosition(id, pos) { local.send(path("servo", id) + "/pos", I(pos)); }
function dcSpeed(id, speed) { local.send(path("DCmotor", id) + "/speed", I(speed)); }
function dcDirection(id, dir) { local.send(path("DCmotor", id) + "/dir", I(dir)); }
function dcFrequency(id, hz) { local.send(path("DCmotor", id) + "/freq", I(hz)); }
function stepperMove(id, steps) { local.send(path("stepper", id) + "/dist", I(steps)); }
function stepperStop(id) { local.send(path("stepper", id) + "/dist", I(0)); }
function stepperSpeed(id, speed) { local.send(path("stepper", id) + "/speed", I(speed)); }
function stripSetLed(id, led, color) { var l = [I(led)]; pushColor(l, color); sendList(path("strip", id) + "/run", l); }
function stripFill(id, color) { var l = []; pushColor(l, color); sendList(path("strip", id) + "/fill", l); }
function stripClear(id) { local.send(path("strip", id) + "/clear"); }
function stripBrightness(id, value) { local.send(path("strip", id) + "/brightness", I(value)); }

// LCD
function lcdPrint(id, text) { local.send(path("LCD", id) + "/print", text); }
function lcdPrintAt(id, col, row, text) {
  local.send(path("LCD", id) + "/setCursor", I(col), I(row));
  local.send(path("LCD", id) + "/print", text);
}
function lcdClear(id) { local.send(path("LCD", id) + "/clear"); }
function lcdClearRow(id, row) { local.send(path("LCD", id) + "/clear", I(row)); }
function lcdHome(id) { local.send(path("LCD", id) + "/home"); }
function lcdSetCursor(id, col, row) { local.send(path("LCD", id) + "/setCursor", I(col), I(row)); }
function lcdProgress(id, percent, row) { local.send(path("LCD", id) + "/drawProgressBar", I(percent), I(row)); }
function lcdSwitch(id, option, on) { local.send(path("LCD", id) + "/" + option, B(on)); }
function lcdCheck(id) { local.send(path("LCD", id) + "/isConnected"); }

// Capteurs particuliers
function encoderReset(id) { local.send(path("encoder", id) + "/reset"); }
function polyButtonAdd(id, pin) { local.send(path("polyButton", id) + "/add", I(pin)); }
function rfidTimeout(id, ms) { local.send(path("rfid", id) + "/timeout", I(ms)); }
function serialPrint(id, text) { local.send(path("serial", id) + "/print", text); }
function serialPrintln(id, text) { local.send(path("serial", id) + "/println", text); }
