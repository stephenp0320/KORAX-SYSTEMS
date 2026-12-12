#include <stdio.h>
#include "daemon/config.h"
#include <string.h>
#include "korax/server.h"
#include <errno.h>
#include <stdlib.h>
#include <getopt.h>
#include "daemon/log.h"
#include <limits.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#define CONFIG_ERR -1
#define CONFIG_OK 0
#define APPLY_CONFIG_CLI_COMPLETE 0

int config_defaults(korax_config_t *cfg) {
    if (cfg == NULL) return CONFIG_ERR;

    snprintf(cfg->socket_path, sizeof(cfg->socket_path), "%s", KX_DEFAULT_SOCKET);
    snprintf(cfg->source_path, sizeof(cfg->source_path), "%s", KX_DEFAULT_SOURCE_PATH);
    snprintf(cfg->track_export_path, sizeof(cfg->track_export_path), "%s", KX_DEFAULT_EXPORT_PATH);
    cfg->expiry_seconds = EXPIRY_SECONDS;
    cfg->log_level = KX_DEFAULT_LOG_LEVEL;
    cfg->thresholds = MAGPIE_DEFAULT_THRESHOLDS;
    cfg->mqtt_enabled = KX_DEFAULT_MQTT_ENABLED;
    snprintf(cfg->mqtt_host, sizeof cfg->mqtt_host,  "%s", KX_DEFAULT_MQTT_HOST);
    cfg->mqtt_port = KX_DEFAULT_MQTT_PORT;
    cfg->mqtt_qos = KX_DEFAULT_MQTT_QOS;
    cfg->mqtt_retain = KX_DEFAULT_MQTT_RETAIN;
    
    snprintf(cfg->mqtt_topic, sizeof cfg->mqtt_topic, "%s", KX_DEFAULT_MQTT_TOPIC);
    cfg->mqtt_tls_ca_path[0] = '\0';
    cfg->mqtt_tls_cert_path[0] = '\0';
    cfg->mqtt_tls_key_path[0] = '\0';
    cfg->mqtt_username[0] = '\0';
    cfg->mqtt_password[0] = '\0';
    snprintf(cfg->mqtt_creds_path, sizeof cfg->mqtt_creds_path, "%s", KX_DEFAULT_MQTT_CREDS_PATH);
    cfg->export_max_mb = KX_DEFAULT_EXPORT_MAX_MB;
    return CONFIG_OK;
}

/* Range checks below are written as !(lo <= v && v <= hi) rather than
 * (v < lo || v > hi): every comparison with NaN is false, so only the
 * negated form rejects NaN. */
static int reject_range(const char *field, double value, const char *open, double lo, double hi, const char *close) {
    log_msg(LOG_ERROR, "invalid config: %s = %g, must be in %s%g, %g%s", field, value, open, lo, hi, close);
    return CONFIG_ERR;
}

int config_validate(const korax_config_t *cfg) {
    if (cfg == NULL) return CONFIG_ERR;
    const magpie_thresholds_t *th = &cfg->thresholds;

    /* Per-field rules. */
    if (!(cfg->expiry_seconds > 0 && cfg->expiry_seconds <= KX_MAX_EXPIRY_SECONDS))
        return reject_range("expiry_seconds", cfg->expiry_seconds, "(", 0, KX_MAX_EXPIRY_SECONDS, "]");
    if (!(th->grace_seconds >= 0 && th->grace_seconds <= KX_MAX_GRACE_SECONDS))
        return reject_range("grace_seconds", th->grace_seconds, "[", 0, KX_MAX_GRACE_SECONDS, "]");
    if (!(th->max_speed_kmh > 0.0 && th->max_speed_kmh <= KX_HARD_MAX_SPEED_KMH))
        return reject_range("max_speed_kmh", th->max_speed_kmh, "(", 0, KX_HARD_MAX_SPEED_KMH, "]");
    if (!(th->min_broadcast_hz > 0.0 && th->min_broadcast_hz <= KX_HARD_MAX_BROADCAST_HZ))
        return reject_range("min_broadcast_hz", th->min_broadcast_hz, "(", 0, KX_HARD_MAX_BROADCAST_HZ, "]");
    if (!(th->max_climb_ms > 0.0f && th->max_climb_ms <= KX_HARD_MAX_CLIMB_MS))
        return reject_range("max_climb_ms", th->max_climb_ms, "(", 0, KX_HARD_MAX_CLIMB_MS, "]");
    if (!(th->id_churn_limit > 0 && th->id_churn_limit <= KX_HARD_MAX_ID_CHURN))
        return reject_range("id_churn_limit", th->id_churn_limit, "(", 0, KX_HARD_MAX_ID_CHURN, "]");
    if (!(th->teleport_threshold > 0.0 && th->teleport_threshold <= KX_HARD_MAX_TELEPORT_KMH))
        return reject_range("teleport_threshold", th->teleport_threshold, "(", 0, KX_HARD_MAX_TELEPORT_KMH, "]");
    if (!(th->max_operator_distance_km > 0.0 && th->max_operator_distance_km <= KX_HARD_MAX_OP_DIST_KM))
        return reject_range("max_operator_distance_km", th->max_operator_distance_km, "(", 0, KX_HARD_MAX_OP_DIST_KM, "]");
    if (!(th->altitude_floor_m > (float)INV_ALT && th->altitude_floor_m < KX_MAX_ALT))
        return reject_range("altitude_floor_m", th->altitude_floor_m, "(", INV_ALT, KX_MAX_ALT, ")");
    if (!(th->max_altitude_m > (float)INV_ALT && th->max_altitude_m <= KX_MAX_ALT))
        return reject_range("max_altitude_m", th->max_altitude_m, "(", INV_ALT, KX_MAX_ALT, "]");
    if (!(th->sensor_lat >= MIN_SENSOR_LAT && th->sensor_lat <= MAX_SENSOR_LAT))
        return reject_range("sensor_lat", th->sensor_lat, "[", MIN_SENSOR_LAT, MAX_SENSOR_LAT, "]");
    if (!(th->sensor_lon >= MIN_SENSOR_LON && th->sensor_lon <= MAX_SENSOR_LON))
        return reject_range("sensor_lon", th->sensor_lon, "[", MIN_SENSOR_LON, MAX_SENSOR_LON, "]");
    if (!(cfg->log_level >= MIN_LOG_LEVEL && cfg->log_level <= MAX_LOG_LEVEL))
        return reject_range("log_level", cfg->log_level, "[", MIN_LOG_LEVEL, MAX_LOG_LEVEL, "]");
    if (!(cfg->mqtt_qos >= KX_MIN_MQTT_QOS && cfg->mqtt_qos <= KX_MAX_MQTT_QOS))
        return reject_range("mqtt_qos", cfg->mqtt_qos, "[", KX_MIN_MQTT_QOS, KX_MAX_MQTT_QOS, "]");
    if (!(cfg->export_max_mb >= KX_MIN_EXPORT_MAX_MB && cfg->export_max_mb <= KX_HARD_MAX_EXPORT_MB))
        return reject_range("export_max_mb", cfg->export_max_mb, "[", KX_MIN_EXPORT_MAX_MB, KX_HARD_MAX_EXPORT_MB, "]");

    /* Cross-field rules. */
    if (th->grace_seconds > cfg->expiry_seconds) {
        log_msg(LOG_ERROR, "invalid config: grace_seconds (%d) must be <= expiry_seconds (%d)", th->grace_seconds, cfg->expiry_seconds);
        return CONFIG_ERR;
    }
    if (th->teleport_threshold <= th->max_speed_kmh) {
        log_msg(LOG_ERROR, "invalid config: teleport_threshold (%g) must be > max_speed_kmh (%g)", th->teleport_threshold, th->max_speed_kmh);
        return CONFIG_ERR;
    }
    if (th->altitude_floor_m >= th->max_altitude_m) {
        log_msg(LOG_ERROR, "invalid config: altitude_floor_m (%g) must be < max_altitude_m (%g)", th->altitude_floor_m, th->max_altitude_m);
        return CONFIG_ERR;
    }
    /* (0,0) is the unset default, not a real sensor site. A sensor on the
     * equator or the Greenwich meridian alone is valid. */
    if (th->has_sensor_pos && th->sensor_lat == 0.0 && th->sensor_lon == 0.0) {
        log_msg(LOG_ERROR, "invalid config: has_sensor_pos is set but sensor_lat/sensor_lon are (0, 0)");
        return CONFIG_ERR;
    }

    return CONFIG_OK;
}

const char *config_resolve_path(int argc, char **argv, const char *env) {
    const char *config_path = KX_DEFAULT_CONFIG_PATH;
    if (env != NULL && env[0] != '\0') config_path = env;

    for (int i = 1; i < argc - 1; i++){
        if (strcmp(argv[i], "--config") == 0){
            config_path = argv[i + 1];
            break;
        }
    }

    return config_path;
}

/* Parse helpers: syntax and C-type fit only. Business ranges live in
 * config_validate(). *out is written only on success. */
static int parse_int(const char *str, int *out) {
    if (str == NULL || out == NULL) return CONFIG_ERR;
    char *end;
    errno = 0;
    long val = strtol(str, &end, 10);
    if (end == str || *end != '\0' || errno == ERANGE) return CONFIG_ERR;
#if LONG_MAX > INT_MAX
    /* Only needed where long is wider than int (LP64); on ILP32 ERANGE covers it. */
    if (val < INT_MIN || val > INT_MAX) return CONFIG_ERR;
#endif
    *out = (int)val;
    return CONFIG_OK;
}

static int parse_double(const char *str, double *out) {
    if (str == NULL || out == NULL) return CONFIG_ERR;
    char *end;
    errno = 0;
    double val = strtod(str, &end);
    if (end == str || *end != '\0' || errno == ERANGE || !isfinite(val)) return CONFIG_ERR;
    *out = val;
    return CONFIG_OK;
}

static int parse_float(const char *str, float *out) {
    double val;
    if (out == NULL || parse_double(str, &val) != CONFIG_OK) return CONFIG_ERR;
    if (val < -FLT_MAX || val > FLT_MAX) return CONFIG_ERR;
    *out = (float)val;
    return CONFIG_OK;
}

static int parse_bool(const char *str, bool *out) {
    if (str == NULL || out == NULL) return CONFIG_ERR;
    if (strcmp(str, "true") == 0 || strcmp(str, "1") == 0)  { *out = true;  return CONFIG_OK; }
    if (strcmp(str, "false") == 0 || strcmp(str, "0") == 0) { *out = false; return CONFIG_OK; }
    return CONFIG_ERR;
}

static int reject_cli(const char *flag, const char *value) {
    log_msg(LOG_ERROR, "invalid value '%s' for %s", value, flag);
    return CONFIG_ERR;
}

int config_load_file(korax_config_t *cfg, const char *path) {
    if (cfg == NULL || path == NULL) return CONFIG_ERR;

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        if (errno == ENOENT) return CONFIG_OK;
        log_msg(LOG_ERROR, "Failed to open the configuration file '%s': %s", path, strerror(errno));
        return CONFIG_ERR;
    }

    char section[32] = "";
    char line[256];
    int line_counter = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_counter++;
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;

        if (*p == '#' || *p == ';' || *p == '\n' || *p == '\r' || *p == '\0') continue;
        if (*p == '[') {
            p++;
            size_t current_size = 0;
            while (*p != ']' && *p != '\0' && *p != '\n' && *p != '\r' && current_size < sizeof(section) - 1) section[current_size++] = *p++;
    
            section[current_size] = '\0';
            if (*p != ']') {
                log_msg(LOG_ERROR, "syntax error on line %d: Malformed section header", line_counter);
                fclose(fp);
                return CONFIG_ERR;
            }
            continue;
        }

        char *eq = strchr(p, '=');
        if (eq != NULL) {
            *eq = '\0';

            char *key = p;
            char *value = eq + 1;
            char *kend = eq - 1;

            while (kend >= key && (*kend == ' ' || *kend == '\t')) *kend-- = '\0';
            while (*value == ' ' || *value == '\t') value++;
            
            char *vend = value + strlen(value) - 1;
            while (vend >= value && (*vend == ' ' || *vend == '\t' || *vend == '\n' || *vend == '\r')) *vend-- = '\0';
            
            char *endptr;
            if (strcmp(section, OUTPUT_SECTION) == 0 && strcmp(key, "socket_path") == 0) {
                strncpy(cfg->socket_path, value, sizeof(cfg->socket_path) - 1);
                cfg->socket_path[sizeof(cfg->socket_path) - 1] = '\0';

            } else if (strcmp(section, OUTPUT_SECTION) == 0 && strcmp(key, "export_max_mb") == 0) {
                int res;
                if (parse_int(value, &res) != CONFIG_OK) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be an integer.", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->export_max_mb = res;

            } else if (strcmp(section, CAPTURE_SECTION) == 0 && strcmp(key, "source") == 0) {
                strncpy(cfg->source_path, value, sizeof(cfg->source_path) - 1);
                cfg->source_path[sizeof(cfg->source_path) - 1] = '\0';

            } else if (strcmp(section, TRACKS_SECTION) == 0 && strcmp(key, "expiry_seconds") == 0) {
                long res = strtol(value, &endptr , 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res < 0 || res > KX_MAX_EXPIRY_SECONDS) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and 300.", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->expiry_seconds = (int)res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "grace_seconds") == 0) {
                long res = strtol(value, &endptr, 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res < 0 || res > KX_MAX_GRACE_SECONDS) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %d.", line_counter, value, key, section, KX_MAX_GRACE_SECONDS);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.grace_seconds = (int)res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "max_speed_kmh") == 0) {
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_HARD_MAX_SPEED_KMH){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %.2f.", line_counter, value, key, section, KX_HARD_MAX_SPEED_KMH);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.max_speed_kmh = res;

            } else if (strcmp(section, LOG_SECTION) == 0 && strcmp(key, "level") == 0) {
                long res = strtol(value, &endptr, 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res < MIN_LOG_LEVEL || res > MAX_LOG_LEVEL) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between %d and %d.", line_counter, value, key, section, MIN_LOG_LEVEL, MAX_LOG_LEVEL);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->log_level = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "id_churn_limit") == 0){
                long res = strtol(value, &endptr, 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_HARD_MAX_ID_CHURN){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %d.", line_counter, value, key, section, KX_HARD_MAX_ID_CHURN);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.id_churn_limit = (int)res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "teleport_threshold") == 0){
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_HARD_MAX_TELEPORT_KMH){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %.2f.", line_counter, value, key, section, KX_HARD_MAX_TELEPORT_KMH);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.teleport_threshold = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 &&  strcmp(key, "min_broadcast_hz") == 0){
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (!(res > 0.0 && res <= KX_HARD_MAX_BROADCAST_HZ)){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be in (0, %.2f].", line_counter, value, key, section, KX_HARD_MAX_BROADCAST_HZ);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.min_broadcast_hz = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "max_climb_ms") == 0){
                float res = strtof(value, &endptr);
                if  (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_HARD_MAX_CLIMB_MS){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %.2f.", line_counter, value, key, section, KX_HARD_MAX_CLIMB_MS);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.max_climb_ms = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "max_altitude_m") == 0){
                float res = strtof(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_MAX_ALT){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %.2f.", line_counter, value, key, section, KX_MAX_ALT);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.max_altitude_m = res;
                
            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "altitude_floor_m") == 0){
                float res = strtof(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res <= (float)INV_ALT || res >= KX_MAX_ALT){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between %.2f and %.2f.", line_counter, value, key, section, (float)INV_ALT, KX_MAX_ALT);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.altitude_floor_m = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "max_operator_distance_km") == 0){
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res > KX_HARD_MAX_OP_DIST_KM){
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and %.2f.", line_counter, value, key, section, KX_HARD_MAX_OP_DIST_KM);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.max_operator_distance_km = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "has_sensor_pos") == 0){
                if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
                    cfg->thresholds.has_sensor_pos = true;
                } else if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
                    cfg->thresholds.has_sensor_pos = false;
                } else {
                    log_msg(LOG_ERROR, "Error line %d: Invalid boolean value '%s' for key '%s' in section '[%s]'", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "sensor_lat") == 0){
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res < MIN_SENSOR_LAT || res > MAX_SENSOR_LAT) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between %.2f and %.2f.", line_counter, value, key, section, MIN_SENSOR_LAT, MAX_SENSOR_LAT);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                /* The not-(0,0) rule is cross-field and order-dependent; config_validate() owns it. */
                cfg->thresholds.sensor_lat = res;

            } else if (strcmp(section, VALIDATOR_SECTION) == 0 && strcmp(key, "sensor_lon") == 0){
                double res = strtod(value, &endptr);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                // range validation
                if (res < MIN_SENSOR_LON || res > MAX_SENSOR_LON) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between %.2f and %.2f.", line_counter, value, key, section, MIN_SENSOR_LON, MAX_SENSOR_LON);
                    fclose(fp);
                    return CONFIG_ERR;
                }
                cfg->thresholds.sensor_lon = res;
            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_host") == 0){
                strncpy(cfg->mqtt_host, value, sizeof(cfg->mqtt_host) - 1);
                cfg->mqtt_host[sizeof(cfg->mqtt_host) - 1] = '\0';

            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_port") == 0){
                long res = strtol(value, &endptr, 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                cfg->mqtt_port = (int)res;

            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_topic") == 0){
                strncpy(cfg->mqtt_topic, value, sizeof(cfg->mqtt_topic) - 1);
                cfg->mqtt_topic[sizeof(cfg->mqtt_topic) - 1] = '\0';
            
            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_qos") == 0){
                long res = strtol(value, &endptr, 10);
                if (endptr == value || *endptr != '\0') return CONFIG_ERR;
                if (res < KX_MIN_MQTT_QOS || res > KX_MAX_MQTT_QOS) {
                    log_msg(LOG_ERROR, "Error line %d: Invalid value '%s' for key '%s' in section '[%s]'. Must be between 0 and 2.", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }
            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_retain") == 0){
                if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
                    cfg->mqtt_retain = true;
                } else if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
                    cfg->mqtt_retain = false;
                } else {
                    log_msg(LOG_ERROR, "Error line %d: Invalid boolean value '%s' for key '%s' in section '[%s]'", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }

            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_enabled") == 0){
                if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
                    cfg->mqtt_enabled = true;
                } else if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
                    cfg->mqtt_enabled = false;
                } else {
                    log_msg(LOG_ERROR, "Error line %d: Invalid boolean value '%s' for key '%s' in section '[%s]'", line_counter, value, key, section);
                    fclose(fp);
                    return CONFIG_ERR;
                }

            } else if (strcmp(section, MQTT_SECTION) == 0 && strcmp(key, "mqtt_creds_path") == 0){
                strncpy(cfg->mqtt_creds_path, value, sizeof(cfg->mqtt_creds_path) - 1);
                cfg->mqtt_creds_path[sizeof(cfg->mqtt_creds_path) - 1] = '\0';

            } else {
                log_msg(LOG_ERROR, "Error line %d: Unknown key '%s' in section '[%s]'", line_counter, key, section);
                fclose(fp);
                return CONFIG_ERR;
            }
        } else {
            log_msg(LOG_ERROR, "Syntax error line %d: Invalid line format", line_counter);
            fclose(fp);
            return CONFIG_ERR;
        }
    }
    fclose(fp);
    return CONFIG_OK;
}

int config_apply_cli(korax_config_t *cfg, int argc, char **argv){
    static struct option opts[] = {
        {"socket",                  required_argument, 0, 's'},
        {"source",                  required_argument, 0, 'f'},
        {"expiry",                  required_argument, 0, 'e'},
        {"grace",                   required_argument, 0, 'g'},
        {"max-speed",               required_argument, 0, 'm'},
        {"log-level",               required_argument, 0, 'l'},
        {"config",                  required_argument, 0, 'c'},
        {"max-operator-distance",   required_argument, 0, 'o'},
        {"teleport-threshold",      required_argument, 0, 't'},
        {"id-churn-limit",          required_argument, 0, 'k'},
        {"min-broadcast-hz",        required_argument, 0, 'v'},
        {"max-climb-ms",            required_argument, 0, 'j'},
        {"altitude-floor-m",        required_argument, 0, 'a'},
        {"max-altitude-m",          required_argument, 0, 'z'},
        {"has-sensor-pos",          required_argument, 0, 'x'},
        {"sensor-lat",              required_argument, 0, 'y'},
        {"sensor-lon",              required_argument, 0, 'w'},
        {"export-max-mb",           required_argument, 0, 'b'},
        {0, 0, 0, 0}
    };
    int c;
    while ((c = getopt_long(argc, argv, "s:f:e:g:m:l:c:o:t:k:v:j:a:z:x:y:w:", opts, NULL)) != -1){
        switch (c){
            case 's':
                strncpy(cfg->socket_path, optarg, sizeof(cfg->socket_path) - 1);
                cfg->socket_path[sizeof(cfg->socket_path) - 1] = '\0';
                break;
            case 'b':
                if (parse_int(optarg, &cfg->export_max_mb) != CONFIG_OK) return reject_cli("--export-max-mb", optarg);
                break;
            case 'f':
                strncpy(cfg->source_path, optarg, sizeof(cfg->source_path) - 1);
                cfg->source_path[sizeof(cfg->source_path) - 1] = '\0';
                break;
            case 'e':
                if (parse_int(optarg, &cfg->expiry_seconds) != CONFIG_OK) return reject_cli("--expiry", optarg);
                break;
            case 'g':
                if (parse_int(optarg, &cfg->thresholds.grace_seconds) != CONFIG_OK) return reject_cli("--grace", optarg);
                break;
            case 'm':
                if (parse_double(optarg, &cfg->thresholds.max_speed_kmh) != CONFIG_OK) return reject_cli("--max-speed", optarg);
                break;
            case 'l':
                if (parse_int(optarg, &cfg->log_level) != CONFIG_OK) return reject_cli("--log-level", optarg);
                break;
            case 'c':
                // The --config option is handled in the main function before calling this function.
                break;
            case 'o':
                if (parse_double(optarg, &cfg->thresholds.max_operator_distance_km) != CONFIG_OK) return reject_cli("--max-operator-distance", optarg);
                break;
            case 't':
                if (parse_double(optarg, &cfg->thresholds.teleport_threshold) != CONFIG_OK) return reject_cli("--teleport-threshold", optarg);
                break;
            case 'k':
                if (parse_int(optarg, &cfg->thresholds.id_churn_limit) != CONFIG_OK) return reject_cli("--id-churn-limit", optarg);
                break;
            case 'v':
                if (parse_double(optarg, &cfg->thresholds.min_broadcast_hz) != CONFIG_OK) return reject_cli("--min-broadcast-hz", optarg);
                break;
            case 'j':
                if (parse_float(optarg, &cfg->thresholds.max_climb_ms) != CONFIG_OK) return reject_cli("--max-climb-ms", optarg);
                break;
            case 'a':
                if (parse_float(optarg, &cfg->thresholds.altitude_floor_m) != CONFIG_OK) return reject_cli("--altitude-floor-m", optarg);
                break;
            case 'z':
                if (parse_float(optarg, &cfg->thresholds.max_altitude_m) != CONFIG_OK) return reject_cli("--max-altitude-m", optarg);
                break;
            case 'x':
                if (parse_bool(optarg, &cfg->thresholds.has_sensor_pos) != CONFIG_OK) return reject_cli("--has-sensor-pos", optarg);
                break;
            case 'y':
                if (parse_double(optarg, &cfg->thresholds.sensor_lat) != CONFIG_OK) return reject_cli("--sensor-lat", optarg);
                break;
            case 'w':
                if (parse_double(optarg, &cfg->thresholds.sensor_lon) != CONFIG_OK) return reject_cli("--sensor-lon", optarg);
                break;
            default:
                return CONFIG_ERR;
        }
    }
    return APPLY_CONFIG_CLI_COMPLETE;
}
