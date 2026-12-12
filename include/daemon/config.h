/*
 * Compiled-in defaults and the config struct for koraxd. See config.c
 * for the load order (defaults -> INI file -> CLI) and the rule that
 * every new numeric knob needs a default here plus a parse branch there.
 */
#ifndef KORAX_DAEMON_CONFIG_H
#define KORAX_DAEMON_CONFIG_H
#include <stdio.h>
#include <stdbool.h>
#include "korax/magpie_validator.h"
#define EXPIRY_SECONDS       10
#define KX_DEFAULT_GRACE     5
#define KX_DEFAULT_MAX_SPEED 150.0
#define KX_DEFAULT_LOG_LEVEL 2
#define KX_DEFAULT_MIN_BROADCAST_HZ 0.5
#define KX_DEFAULT_MAX_CLIMB 20.0
#define KX_DEFAULT_ALT_FLOOR -500.0
#define KX_DEFAULT_MAX_ALT MAX_ALT
#define KX_DEFAULT_MAX_OP_DIST 5.0
#define KX_DEFAULT_MQTT_ENABLED false
#define KX_DEFAULT_MQTT_HOST    "localhost"
#define KX_DEFAULT_MQTT_PORT    1883
#define KX_DEFAULT_MQTT_TOPIC   "korax/tracks"
#define KX_DEFAULT_MQTT_CREDS_PATH "private/credentials.txt"
#define KX_DEFAULT_SENSOR_LAT 0.0
#define KX_DEFAULT_SENSOR_LON 0.0
#define KX_DEFAULT_HAS_SENSOR_LOCATION false
#define KX_DEFAULT_ID_CHURN_LIMIT 2
#define KX_DEFAULT_TELEPORT_THRESHOLD 5000.0
#define KX_MAX_EXPIRY_SECONDS 300
#define KX_MAX_GRACE_SECONDS 60
/* Hard limits: the widest values config_validate() accepts. Kept separate
 * from the defaults (MAGPIE_DEFAULT_THRESHOLDS) so an operator can loosen a
 * threshold as well as tighten it. */
#define KX_HARD_MAX_SPEED_KMH      500.0
#define KX_HARD_MAX_BROADCAST_HZ   2.0
#define KX_HARD_MAX_CLIMB_MS       100.0
#define KX_HARD_MAX_OP_DIST_KM     100.0
#define KX_HARD_MAX_ID_CHURN       100
#define KX_HARD_MAX_TELEPORT_KMH   50000.0
#define KX_MIN_MQTT_QOS 0
#define KX_MAX_MQTT_QOS 2
#define KX_DEFAULT_MQTT_QOS 0
#define KX_DEFAULT_MQTT_RETAIN false
#define KX_DEFAULT_CONFIG_PATH "/etc/korax/korax.conf"
#define KX_DEFAULT_EXPORT_PATH "/var/lib/korax/track_export.json"
#define OUTPUT_SECTION "output"
#define CAPTURE_SECTION "capture"
#define TRACKS_SECTION "tracks"
#define VALIDATOR_SECTION "validator"
#define LOG_SECTION "log"
#define MQTT_SECTION "mqtt"
#define MAX_EXPORT_PATH_LENGTH 256
#define KX_DEFAULT_EXPORT_MAX_MB 10
#define KX_MIN_EXPORT_MAX_MB 1
#define KX_HARD_MAX_EXPORT_MB 1024

/* Mirrors [output]/[capture]/[tracks]/[validator]/[log]/[mqtt] INI sections. */
typedef struct {
    char   socket_path[108];
    char   source_path[256];
    int    expiry_seconds;
    int    log_level;
    bool   mqtt_enabled;
    char   mqtt_host[256];
    int    mqtt_port;
    char   mqtt_topic[128];
    char   mqtt_tls_ca_path[256];
    char   mqtt_tls_cert_path[256]; 
    char   mqtt_tls_key_path[256];
    char   mqtt_username[128];
    char   mqtt_password[128];
    char   mqtt_creds_path[256];
    int   mqtt_qos;
    bool  mqtt_retain;
    char  track_export_path[256];
    int export_max_mb;
    magpie_thresholds_t thresholds;
} korax_config_t;

int config_defaults(korax_config_t *cfg);
int config_load_file(korax_config_t *cfg, const char *path);
int config_apply_cli(korax_config_t *cfg, int argc, char **argv);
/* Checks every field and cross-field rule; logs the first failure.
 * Call once, after defaults -> file -> CLI. */
int config_validate(const korax_config_t *cfg);
const char *config_resolve_path(int argc, char **argv, const char *env);
#endif
