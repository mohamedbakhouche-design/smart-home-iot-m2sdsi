# Smart Home IoT – Mini-projet M2 SDSI

Maison intelligente connectée au Cloud : trois sous-systèmes IoT (ESP32 simulés sur Wokwi) qui publient leurs mesures en **MQTT sur TLS** vers **AWS IoT Core**. Le Cloud traite les messages, envoie des alertes par e-mail, historise les données et affiche tout sur un tableau de bord **Grafana** unique.

**Trinôme :** Bakhouche Mohamed Soultane – Lamrizegar Souad Malak – Ouaret Hadil Houria
**Université Constantine 2 – Master 2 SDSI – 2026/2027**

## Architecture

```
ESP32 (Wokwi) --MQTT/TLS 8883--> AWS IoT Core --Règle IoT (SQL)--> AWS Lambda
                                                                      |-> SNS (e-mail d'alerte)
                                                                      |-> DynamoDB (historique)
                                                                      |-> CloudWatch (métriques) --> Grafana (EC2)
```

Cisco Packet Tracer modélise le réseau local de la maison (routeur sans fil, serveur IoT, objets connectés). Dans notre mise en œuvre réelle, les ESP32 simulés se connectent directement à AWS IoT Core via Internet.

## Les trois groupes

| Groupe | Matériel | Topic MQTT | Fonction Lambda |
|---|---|---|---|
| 1 – Sécurité | PIR + bouton (porte) + LED/buzzer | `maison/securite/evenement` | `MaisonSecurityAlert` |
| 2 – Énergie | 2 potentiomètres + relais + 3 LED | `maison/energie/mesure` (publication), `maison/energie/lumiere/cmd` (commande) | `MaisonEnergyControl` |
| 3 – Environnement | DHT22 + capteur gaz MQ-2 + LED | `maison/environnement/mesure` | `MaisonEnvironmentAlert` |

**Fonctionnement :**
- **Sécurité :** l'ESP32 publie `{motion, door_open, intrusion, device}`. En cas d'intrusion, la Lambda envoie un e-mail (SNS), enregistre l'événement dans DynamoDB et émet des métriques CloudWatch.
- **Énergie :** l'ESP32 publie la puissance de la lampe, de la clim et le total toutes les 5 s. Alerte e-mail si le total dépasse 1200 W. Si aucun mouvement n'est détecté et que la porte est fermée, la Lambda publie `{"light":"off"}` sur le topic de commande et le relais éteint la lampe.
- **Environnement :** l'ESP32 publie température, humidité, niveau de gaz et état fumée. Alerte e-mail si la température dépasse 35 °C ou si de la fumée est détectée.

## Services AWS utilisés

AWS IoT Core (broker MQTT, Things, certificats X.509, politique), règles IoT, AWS Lambda (Python 3.12), Amazon SNS, Amazon DynamoDB, Amazon CloudWatch (logs et métriques), Amazon EC2 (serveur Grafana), IAM.

## Structure du dépôt

- `groupe1-securite/` – sketch ESP32, `diagram.json` Wokwi, Lambda
- `groupe2-energie/` – sketch ESP32, `diagram.json` Wokwi, Lambda
- `groupe3-environnement/` – sketch ESP32, `diagram.json` Wokwi, Lambda
- `grafana/` – export JSON du tableau de bord
- `docs/` – schéma d'architecture et rapport

## Mise en route

1. Dans AWS IoT Core, créer un Thing par appareil, générer un certificat, l'activer et lui attacher une politique limitée aux ressources `maison/*`.
2. Dans chaque sketch, renseigner l'endpoint AWS IoT et coller le certificat de l'appareil et la clé privée.
3. Créer les règles IoT (`SELECT * FROM '<topic>'`) avec une action Lambda.
4. Déployer les fonctions Lambda et configurer leurs variables d'environnement (ARN du topic SNS, nom de la table DynamoDB, etc.).
5. Créer les tables DynamoDB et les topics SNS, puis confirmer l'abonnement e-mail.
6. Lancer les simulations Wokwi.
7. Dans Grafana (CloudWatch comme source de données), importer le fichier du dossier `grafana/`.

## Sécurité

### Données sensibles
Ce dépôt **ne contient aucune donnée secrète**. Les éléments suivants ont été remplacés par des espaces réservés :

| Élément | Valeur dans le dépôt |
|---|---|
| Certificat de l'appareil | `PASTE_YOUR_DEVICE_CERTIFICATE_HERE` |
| Clé privée | `PASTE_YOUR_PRIVATE_KEY_HERE` |
| Endpoint AWS IoT | `<YOUR_ENDPOINT>-ats.iot.us-east-1.amazonaws.com` |
| Identifiant de compte AWS (ARN) | `<ACCOUNT_ID>` |

Seul le certificat racine public *Amazon Root CA 1* est conservé. Le fichier `.gitignore` empêche l'ajout de fichiers `*.pem`, `*.key` et `*.crt`.

### Mesures de sécurité du projet
- **Chiffrement :** MQTT sur TLS 1.2 (port 8883).
- **Authentification mutuelle :** chaque ESP32 vérifie AWS avec le certificat racine Amazon, et AWS vérifie l'appareil grâce à son certificat X.509.
- **Politique IoT au moindre privilège :**
  - `iot:Connect` limité à `client/maison-*`
  - `iot:Publish` et `iot:Receive` limités à `topic/maison/*`
  - `iot:Subscribe` limité à `topicfilter/maison/*`
- **Un identifiant client MQTT par appareil**, car AWS n'autorise qu'une connexion par identifiant.
- **Permissions IAM :** les fonctions Lambda utilisent un rôle IAM, et Grafana lit CloudWatch grâce au profil d'instance EC2, sans clé d'accès stockée.

## Protocoles et outils

MQTT sur TLS 1.2 (port 8883), Wi-Fi, JSON, Wokwi, Cisco Packet Tracer, AWS Academy Learner Lab, Grafana.
