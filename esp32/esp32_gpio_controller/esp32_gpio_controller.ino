/*
 * ============================================================
 *  ESP32 GPIO Controller — Serveur Web WiFi Access Point
 * ============================================================
 *
 *  CONCEPT : L'ESP32 crée son propre réseau WiFi (Access Point)
 *  et héberge un mini serveur web. Le téléphone se connecte
 *  au réseau WiFi de l'ESP32, puis envoie des requêtes HTTP
 *  pour contrôler les GPIO.
 *
 *  Bibliothèques nécessaires (déjà incluses dans le core ESP32) :
 *    - WiFi.h      → gestion WiFi
 *    - WebServer.h → serveur HTTP
 *
 *  Comment installer le support ESP32 dans Arduino IDE :
 *    Fichier → Préférences → URL gestionnaire de cartes :
 *    https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
 *    Puis : Outils → Type de carte → Gestionnaire → chercher "esp32"
 * ============================================================
 */

#include <WiFi.h>
#include <WebServer.h>

// ─── Configuration du réseau WiFi ────────────────────────────
// SSID = nom du réseau WiFi que l'ESP32 va créer
// Le mot de passe doit faire minimum 8 caractères
const char* AP_SSID     = "ESP32-Controller";
const char* AP_PASSWORD = "esp32ctrl";

// ─── Broches GPIO à contrôler ────────────────────────────────
// On utilise des constantes pour éviter les "nombres magiques"
const uint8_t PIN_25 = 25;
const uint8_t PIN_26 = 26;

// ─── État actuel des GPIO (mémoire du programme) ─────────────
// Ces variables mémorisent si chaque GPIO est allumé ou éteint
bool etat25 = false;
bool etat26 = false;

// ─── Création du serveur web sur le port 80 ──────────────────
// Port 80 = port HTTP standard (celui utilisé par les navigateurs)
WebServer server(80);

// ─────────────────────────────────────────────────────────────
//  PAGE HTML PRINCIPALE  (servie à la racine "/")
//  C'est toute l'application PWA embarquée dans l'ESP32 !
//  On utilise R"rawliteral(...)rawliteral" pour écrire du HTML
//  sur plusieurs lignes sans se soucier des guillemets.
// ─────────────────────────────────────────────────────────────
const char HTML_PAGE[] = R"rawliteral(
<!DOCTYPE html>
<html lang="fr">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
  <meta name="theme-color" content="#0f0f1a">
  <meta name="mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-capable" content="yes">
  <meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
  <meta name="apple-mobile-web-app-title" content="ESP32 Ctrl">
  <title>ESP32 Controller</title>
  <link rel="manifest" href="/manifest.json">
  <style>
    /* ── Variables CSS (palette de couleurs) ── */
    :root {
      --bg:     #0f0f1a;
      --card:   #1e1e2e;
      --border: #2d2d3e;
      --green:  #22c55e;
      --red:    #ef4444;
      --text:   #e2e8f0;
      --muted:  #64748b;
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }

    body {
      background: var(--bg);
      color: var(--text);
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
      min-height: 100vh;
      max-width: 480px;
      margin: 0 auto;
    }

    /* ── En-tête ── */
    header {
      background: var(--card);
      padding: 20px;
      text-align: center;
      border-bottom: 1px solid var(--border);
      position: sticky;
      top: 0;
      z-index: 10;
    }
    header h1 { font-size: 1.4rem; font-weight: 700; }
    header p  { font-size: 0.8rem; color: var(--muted); margin-top: 4px; }

    /* ── Barre de statut connexion ── */
    #status-bar {
      display: flex;
      align-items: center;
      gap: 10px;
      padding: 10px 20px;
      background: #0a0a14;
      font-size: 0.82rem;
      color: var(--muted);
    }
    #status-dot {
      width: 9px; height: 9px;
      border-radius: 50%;
      background: var(--muted);
      flex-shrink: 0;
      transition: background 0.4s;
    }
    #status-dot.ok    { background: var(--green); box-shadow: 0 0 6px var(--green); }
    #status-dot.error { background: var(--red);   box-shadow: 0 0 6px var(--red);   }

    /* ── Conteneur principal ── */
    .container {
      padding: 20px;
      display: flex;
      flex-direction: column;
      gap: 16px;
    }

    /* ── Carte GPIO ── */
    .gpio-card {
      background: var(--card);
      border-radius: 18px;
      padding: 26px 22px;
      border: 1.5px solid var(--border);
      transition: border-color 0.3s, box-shadow 0.3s;
    }
    .gpio-card.on {
      border-color: var(--green);
      box-shadow: 0 0 24px rgba(34,197,94,0.12);
    }

    /* En-tête de la carte */
    .card-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 22px;
    }
    .card-label { font-size: 1.05rem; font-weight: 600; }
    .card-pin {
      font-size: 0.72rem;
      color: var(--muted);
      background: var(--border);
      padding: 4px 12px;
      border-radius: 20px;
    }

    /* Indicateur état (icône + texte) */
    .state-display {
      text-align: center;
      margin-bottom: 24px;
    }
    .state-icon { font-size: 2.8rem; margin-bottom: 8px; }
    .state-text {
      font-size: 1.6rem;
      font-weight: 700;
      color: var(--muted);
      transition: color 0.3s;
      letter-spacing: 2px;
    }
    .state-text.on { color: var(--green); }

    /* Bouton toggle */
    .toggle-btn {
      width: 100%;
      padding: 15px;
      border: none;
      border-radius: 12px;
      font-size: 1rem;
      font-weight: 600;
      letter-spacing: 0.5px;
      cursor: pointer;
      transition: transform 0.15s, opacity 0.2s;
      color: white;
    }
    .toggle-btn:active  { transform: scale(0.97); }
    .toggle-btn:disabled{ opacity: 0.45; cursor: not-allowed; }
    .btn-activer  { background: linear-gradient(135deg, #22c55e, #16a34a); }
    .btn-desact   { background: linear-gradient(135deg, #ef4444, #dc2626); }

    /* ── Pied de page ── */
    footer {
      text-align: center;
      padding: 20px;
      color: var(--muted);
      font-size: 0.72rem;
    }
  </style>
</head>
<body>

  <header>
    <h1>&#9889; ESP32 Controller</h1>
    <p>Contr&#244;le GPIO via WiFi</p>
  </header>

  <div id="status-bar">
    <div id="status-dot"></div>
    <span id="status-text">Connexion en cours...</span>
  </div>

  <div class="container">

    <!-- ── Carte GPIO 25 ── -->
    <div class="gpio-card" id="card-25">
      <div class="card-header">
        <span class="card-label">Sortie 1</span>
        <span class="card-pin">GPIO 25</span>
      </div>
      <div class="state-display">
        <div class="state-icon" id="icon-25">&#9899;</div>
        <div class="state-text" id="text-25">OFF</div>
      </div>
      <button class="toggle-btn btn-activer" id="btn-25" onclick="toggleGPIO(25)">
        Activer
      </button>
    </div>

    <!-- ── Carte GPIO 26 ── -->
    <div class="gpio-card" id="card-26">
      <div class="card-header">
        <span class="card-label">Sortie 2</span>
        <span class="card-pin">GPIO 26</span>
      </div>
      <div class="state-display">
        <div class="state-icon" id="icon-26">&#9899;</div>
        <div class="state-text" id="text-26">OFF</div>
      </div>
      <button class="toggle-btn btn-activer" id="btn-26" onclick="toggleGPIO(26)">
        Activer
      </button>
    </div>

  </div>

  <footer>ESP32 GPIO Controller &mdash; 192.168.4.1</footer>

  <script>
    // ── L'IP de l'ESP32 en mode Access Point est toujours 192.168.4.1 ──
    // Si la page est ouverte depuis l'ESP32 lui-même, on utilise l'hôte courant
    const BASE = 'http://' + (location.hostname || '192.168.4.1');

    // Mémoire locale des états GPIO
    const etats = { 25: false, 26: false };

    // ── Met à jour l'affichage d'une carte ──────────────────────
    function mettreAJourUI(pin, actif) {
      etats[pin] = actif;
      const card = document.getElementById('card-' + pin);
      const icon = document.getElementById('icon-' + pin);
      const text = document.getElementById('text-' + pin);
      const btn  = document.getElementById('btn-'  + pin);

      if (actif) {
        card.classList.add('on');
        icon.innerHTML = '&#128161;';   // ampoule allumée
        text.textContent = 'ON';
        text.classList.add('on');
        btn.textContent = 'D\u00e9sactiver';
        btn.className = 'toggle-btn btn-desact';
      } else {
        card.classList.remove('on');
        icon.innerHTML = '&#9899;';     // cercle noir
        text.textContent = 'OFF';
        text.classList.remove('on');
        btn.textContent = 'Activer';
        btn.className = 'toggle-btn btn-activer';
      }
    }

    // ── Affiche le statut de connexion ──────────────────────────
    function setConnexion(ok) {
      const dot = document.getElementById('status-dot');
      const txt = document.getElementById('status-text');
      dot.className = ok ? 'ok' : 'error';
      txt.textContent = ok
        ? 'Connect\u00e9 \u2014 192.168.4.1'
        : 'D\u00e9connect\u00e9 \u2014 Rejoingnez le WiFi "ESP32-Controller"';
    }

    // ── Récupère l'état actuel des GPIO sur l'ESP32 ─────────────
    // Concept : requête HTTP GET → l'ESP32 répond en JSON
    async function lireEtats() {
      try {
        const rep  = await fetch(BASE + '/status', { signal: AbortSignal.timeout(2500) });
        const data = await rep.json();
        // data = { "gpio25": 0, "gpio26": 1 }  par exemple
        mettreAJourUI(25, data.gpio25 === 1);
        mettreAJourUI(26, data.gpio26 === 1);
        setConnexion(true);
      } catch (e) {
        setConnexion(false);
      }
    }

    // ── Envoie une commande de basculement à l'ESP32 ────────────
    // Concept : on calcule le nouvel état (inverse de l'actuel)
    //           puis on envoie GET /gpio?pin=25&state=1
    async function toggleGPIO(pin) {
      const btn      = document.getElementById('btn-' + pin);
      btn.disabled   = true;
      const nouvelEtat = etats[pin] ? 0 : 1;

      try {
        const url = BASE + '/gpio?pin=' + pin + '&state=' + nouvelEtat;
        const rep  = await fetch(url, { signal: AbortSignal.timeout(2500) });
        const data = await rep.json();
        // { "pin": 25, "state": 1 }
        mettreAJourUI(pin, data.state === 1);
      } catch (e) {
        // En cas d'erreur réseau, on re-lit l'état réel
        await lireEtats();
      } finally {
        btn.disabled = false;
      }
    }

    // ── Enregistrement du Service Worker (PWA) ──────────────────
    // Note : le Service Worker nécessite HTTPS pour fonctionner
    // pleinement. Sur HTTP local il sera ignoré par le navigateur,
    // mais l'app reste utilisable et installable via Chrome Android.
    if ('serviceWorker' in navigator) {
      navigator.serviceWorker.register('/sw.js').catch(() => {
        console.log('SW non enregistre (HTTP sans HTTPS)');
      });
    }

    // ── Démarrage : lecture immédiate + polling toutes les 3s ───
    lireEtats();
    setInterval(lireEtats, 3000);
  </script>
</body>
</html>
)rawliteral";

// ─────────────────────────────────────────────────────────────
//  MANIFEST.JSON  — Métadonnées PWA
//  Permet au navigateur Chrome de proposer "Ajouter à l'écran
//  d'accueil", ce qui donne une expérience d'app native.
// ─────────────────────────────────────────────────────────────
const char MANIFEST_JSON[] = R"rawliteral(
{
  "name": "ESP32 GPIO Controller",
  "short_name": "ESP32 Ctrl",
  "description": "Controle GPIO ESP32 via WiFi",
  "start_url": "/",
  "display": "standalone",
  "background_color": "#0f0f1a",
  "theme_color": "#0f0f1a",
  "orientation": "portrait",
  "icons": [
    {
      "src": "data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text y='.9em' font-size='90'>⚡</text></svg>",
      "sizes": "any",
      "type": "image/svg+xml",
      "purpose": "any maskable"
    }
  ]
}
)rawliteral";

// ─────────────────────────────────────────────────────────────
//  SERVICE WORKER  — Cache pour usage hors-ligne
//  (actif uniquement si le site est servi en HTTPS)
// ─────────────────────────────────────────────────────────────
const char SERVICE_WORKER[] = R"rawliteral(
const CACHE = 'esp32-ctrl-v1';
self.addEventListener('install', e => {
  e.waitUntil(caches.open(CACHE).then(c => c.addAll(['/'])));
});
self.addEventListener('fetch', e => {
  e.respondWith(caches.match(e.request).then(r => r || fetch(e.request)));
});
)rawliteral";


// ─────────────────────────────────────────────────────────────
//  GESTIONNAIRES DE ROUTES HTTP
//  Chaque fonction "handle..." est appelée quand le navigateur
//  fait une requête sur l'URL correspondante.
// ─────────────────────────────────────────────────────────────

// GET /  →  Envoie la page HTML
void handleRacine() {
  server.send(200, "text/html; charset=utf-8", HTML_PAGE);
}

// GET /manifest.json  →  Métadonnées PWA
void handleManifest() {
  server.send(200, "application/json", MANIFEST_JSON);
}

// GET /sw.js  →  Service Worker
void handleServiceWorker() {
  server.send(200, "application/javascript", SERVICE_WORKER);
}

// GET /status  →  Renvoie l'état des deux GPIO en JSON
// Exemple de réponse : {"gpio25":0,"gpio26":1}
void handleStatus() {
  // On ajoute un header CORS pour permettre les requêtes cross-origin
  server.sendHeader("Access-Control-Allow-Origin", "*");
  String json = "{\"gpio25\":" + String(etat25 ? 1 : 0)
              + ",\"gpio26\":" + String(etat26 ? 1 : 0) + "}";
  server.send(200, "application/json", json);
}

// GET /gpio?pin=25&state=1  →  Contrôle un GPIO
// Paramètres URL :
//   pin   = 25 ou 26
//   state = 1 (activer) ou 0 (désactiver)
void handleGPIO() {
  // Vérification des paramètres obligatoires
  if (!server.hasArg("pin") || !server.hasArg("state")) {
    server.send(400, "application/json", "{\"erreur\":\"Parametres manquants\"}");
    return;
  }

  int pin   = server.arg("pin").toInt();
  int state = server.arg("state").toInt();

  // Application de l'état sur le bon GPIO
  if (pin == 25) {
    etat25 = (state == 1);
    digitalWrite(PIN_25, etat25 ? HIGH : LOW);
    Serial.printf("[GPIO] Pin 25 → %s\n", etat25 ? "ON" : "OFF");
  }
  else if (pin == 26) {
    etat26 = (state == 1);
    digitalWrite(PIN_26, etat26 ? HIGH : LOW);
    Serial.printf("[GPIO] Pin 26 → %s\n", etat26 ? "ON" : "OFF");
  }
  else {
    server.send(400, "application/json", "{\"erreur\":\"Pin invalide\"}");
    return;
  }

  server.sendHeader("Access-Control-Allow-Origin", "*");
  String json = "{\"pin\":" + String(pin) + ",\"state\":" + String(state) + "}";
  server.send(200, "application/json", json);
}


// ─────────────────────────────────────────────────────────────
//  SETUP  — S'exécute une seule fois au démarrage
// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n========================================");
  Serial.println("   ESP32 GPIO Controller — Démarrage");
  Serial.println("========================================");

  // ── 1. Configuration des GPIO ──────────────────────────────
  // OUTPUT = la broche pilote une sortie (LED, relais, etc.)
  pinMode(PIN_25, OUTPUT);
  pinMode(PIN_26, OUTPUT);
  digitalWrite(PIN_25, LOW);   // État initial : éteint
  digitalWrite(PIN_26, LOW);
  Serial.println("[GPIO] Pins 25 et 26 configurés en sortie");

  // ── 2. Démarrage du point d'accès WiFi ────────────────────
  // softAP = "software Access Point"
  // L'ESP32 crée un réseau WiFi, comme une box internet miniature
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println("[WiFi] Point d'accès créé !");
  Serial.print("[WiFi] SSID     : "); Serial.println(AP_SSID);
  Serial.print("[WiFi] Mot de passe : "); Serial.println(AP_PASSWORD);
  Serial.print("[WiFi] IP       : "); Serial.println(WiFi.softAPIP());

  // ── 3. Déclaration des routes du serveur web ───────────────
  // Concept : on associe une URL à une fonction C++
  //   Quand le navigateur demande "/"  → handleRacine() est appelé
  //   Quand il demande "/gpio?..."     → handleGPIO() est appelé
  server.on("/",             handleRacine);
  server.on("/manifest.json",handleManifest);
  server.on("/sw.js",        handleServiceWorker);
  server.on("/status",       handleStatus);
  server.on("/gpio",         handleGPIO);

  // ── 4. Démarrage du serveur ────────────────────────────────
  server.begin();
  Serial.println("[HTTP] Serveur démarré sur le port 80");
  Serial.println("========================================");
  Serial.println("  Connectez votre téléphone au WiFi :");
  Serial.println("  SSID : ESP32-Controller");
  Serial.println("  MDP  : esp32ctrl");
  Serial.println("  Puis ouvrez : http://192.168.4.1");
  Serial.println("========================================\n");
}


// ─────────────────────────────────────────────────────────────
//  LOOP  — S'exécute en boucle infiniment
// ─────────────────────────────────────────────────────────────
void loop() {
  // handleClient() traite les requêtes HTTP en attente.
  // C'est ce qui permet au serveur web de fonctionner.
  // Sans cette ligne, le serveur ne répondrait jamais !
  server.handleClient();
}
