/*
 * Service Worker — ESP32 GPIO Controller
 *
 * CONCEPT : Un Service Worker est un script qui s'exécute en
 * arrière-plan dans le navigateur, indépendamment de la page.
 * Il peut intercepter les requêtes réseau et mettre en cache
 * des ressources pour un usage hors-ligne.
 *
 * LIMITATION IMPORTANTE :
 * Les Service Workers nécessitent HTTPS (ou localhost).
 * L'ESP32 servant la page en HTTP simple, ce fichier sera
 * chargé mais le SW ne s'enregistrera pas dans la plupart
 * des navigateurs. Cela n'empêche pas l'app de fonctionner.
 */

const CACHE_NAME = 'esp32-ctrl-v1';
const RESSOURCES = ['/'];

// ── Installation : mise en cache des ressources ────────────
self.addEventListener('install', event => {
  event.waitUntil(
    caches.open(CACHE_NAME).then(cache => {
      return cache.addAll(RESSOURCES);
    })
  );
});

// ── Activation : nettoyage des anciens caches ──────────────
self.addEventListener('activate', event => {
  event.waitUntil(
    caches.keys().then(cles => {
      return Promise.all(
        cles
          .filter(cle => cle !== CACHE_NAME)
          .map(cle => caches.delete(cle))
      );
    })
  );
});

// ── Interception des requêtes ──────────────────────────────
// Stratégie : "Network first" pour les requêtes /gpio et /status
//             (on veut toujours les données fraîches de l'ESP32)
//             "Cache first" pour la page principale
self.addEventListener('fetch', event => {
  const url = new URL(event.request.url);

  // Pour les API (gpio, status) → toujours aller sur le réseau
  if (url.pathname === '/gpio' || url.pathname === '/status') {
    event.respondWith(fetch(event.request));
    return;
  }

  // Pour le reste (page HTML) → cache en priorité
  event.respondWith(
    caches.match(event.request).then(reponseCache => {
      return reponseCache || fetch(event.request);
    })
  );
});
