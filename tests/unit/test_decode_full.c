#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "korax/raven_decode.h"
#include "korax/rook_track.h"
#include "korax/magpie_validator.h"
#include "korax/output_json.h"
#include "korax/server.h"
#include "korax/capture.h"
#include "korax/pipeline.h"
#include "daemon/config.h"
#include "daemon/log.h"
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <getopt.h>
#include <math.h>

static int tests_run = 0;
static int tests_failed = 0;

#define ASSERT_TRUE(cond, msg)                                               \
    do { tests_run++;                                                        \
        if (!(cond)) { tests_failed++;                                       \
            printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

#define ASSERT_EQ_INT(actual, expected, msg)                                 \
    do { tests_run++;                                                        \
        long long a_ = (long long)(actual), e_ = (long long)(expected);      \
        if (a_ != e_) { tests_failed++;                                      \
            printf("FAIL: %s (line %d) expected %lld got %lld\n",            \
                   msg, __LINE__, e_, a_); } } while (0)

#define ASSERT_EQ_STR(actual, expected, msg)                                 \
    do { tests_run++;                                                        \
        if (strcmp((actual), (expected)) != 0) { tests_failed++;            \
            printf("FAIL: %s (line %d) expected '%s' got '%s'\n",            \
                   msg, __LINE__, (expected), (actual)); } } while (0)

#define ASSERT_NEAR(actual, expected, tol, msg)                              \
    do { tests_run++;                                                        \
        double d_ = (double)(actual) - (double)(expected);                   \
        if (d_ < 0) d_ = -d_;                                                \
        if (d_ > (tol)) { tests_failed++;                                    \
            printf("FAIL: %s (line %d) expected %.7f got %.7f\n",            \
                   msg, __LINE__, (double)(expected), (double)(actual)); } } while (0)

/* ---- Real ODID wire fixtures (generated, protocol version 2) ---- */

/* Basic ID: UAType=2 (multirotor), IDType=1 (serial), UASID="1581F5BJD248Q00A8XVX" */
static const uint8_t PKT_BASIC[25] = { 0x02, 0x12, 0x31, 0x35, 0x38, 0x31, 0x46, 0x35, 0x42, 0x4A, 0x44, 0x32, 0x34, 0x38, 0x51, 0x30, 0x30, 0x41, 0x38, 0x58, 0x56, 0x58, 0x00, 0x00, 0x00 };

/* Location: airborne, HeightType=over-ground, Direction=215, SpeedH=12.0, SpeedV=-3.0,
   Lat=51.4778, Lon=-0.0014, AltBaro=120, AltGeo=125.5, Height=60,
   HorizAcc=11, VertAcc=6, BaroAcc=6, SpeedAcc=4, TSAcc=2, TimeStamp=1234.5 */
static const uint8_t PKT_LOCATION[25] = { 0x12, 0x26, 0x23, 0x30, 0xFA, 0x90, 0xE3, 0xAE, 0x1E, 0x50, 0xC9, 0xFF, 0xFF, 0xC0, 0x08, 0xCB, 0x08, 0x48, 0x08, 0x6B, 0x64, 0x39, 0x30, 0x02, 0x00 };

/* Auth page 0: AuthType=1, DataPage=0, LastPageIndex=2, Length=63, TS=0x12345678, AuthData=0x10..0x20 */
static const uint8_t PKT_AUTH[25] = { 0x22, 0x10, 0x02, 0x3F, 0x78, 0x56, 0x34, 0x12, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20 };

/* Self ID: DescType=1 (emergency), Desc="Inspection Flight" */
static const uint8_t PKT_SELFID[25] = { 0x32, 0x01, 0x49, 0x6E, 0x73, 0x70, 0x65, 0x63, 0x74, 0x69, 0x6F, 0x6E, 0x20, 0x46, 0x6C, 0x69, 0x67, 0x68, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

/* System: OpLocType=2(fixed), Classification=1(EU), OpLat=52.3, OpLon=4.9, AreaCount=1,
   AreaRadius=500, Ceiling=150, Floor=20, CategoryEU=1(open), ClassEU=2(class1),
   OpAltGeo=105, Timestamp=12345678 */
static const uint8_t PKT_SYSTEM[25] = { 0x42, 0x06, 0xC0, 0x58, 0x2C, 0x1F, 0x40, 0xAE, 0xEB, 0x02, 0x01, 0x00, 0x32, 0xFC, 0x08, 0xF8, 0x07, 0x12, 0xA2, 0x08, 0x4E, 0x61, 0xBC, 0x00, 0x00 };

/* Operator ID: OperatorIdType=0, OperatorId="GBR-OP-12345678ABCDE" */
static const uint8_t PKT_OPID[25] = { 0x52, 0x00, 0x47, 0x42, 0x52, 0x2D, 0x4F, 0x50, 0x2D, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x41, 0x42, 0x43, 0x44, 0x45, 0x00, 0x00, 0x00 };

/* Message Pack: header (type F, SingleMessageSize=25, count=3) + BasicID, Location, System */
static const uint8_t PKT_PACK[78] = { 0xF2, 0x19, 0x03, 0x02, 0x12, 0x31, 0x35, 0x38, 0x31, 0x46, 0x35, 0x42, 0x4A, 0x44, 0x32, 0x34, 0x38, 0x51, 0x30, 0x30, 0x41, 0x38, 0x58, 0x56, 0x58, 0x00, 0x00, 0x00, 0x12, 0x26, 0x23, 0x30, 0xFA, 0x90, 0xE3, 0xAE, 0x1E, 0x50, 0xC9, 0xFF, 0xFF, 0xC0, 0x08, 0xCB, 0x08, 0x48, 0x08, 0x6B, 0x64, 0x39, 0x30, 0x02, 0x00, 0x42, 0x06, 0xC0, 0x58, 0x2C, 0x1F, 0x40, 0xAE, 0xEB, 0x02, 0x01, 0x00, 0x32, 0xFC, 0x08, 0xF8, 0x07, 0x12, 0xA2, 0x08, 0x4E, 0x61, 0xBC, 0x00, 0x00 };

static void test_string_helpers(void)
{
    ASSERT_EQ_STR(uatype_to_str(DRONE_ID_UATYPE_HELICOPTER_OR_MULTIROTOR), "UATYPE_HELICOPTER_OR_MULTIROTOR", "uatype multirotor");
    ASSERT_EQ_STR(uatype_to_str((DRONE_ID_uatype_t)99), "UATYPE_UNKNOWN", "uatype unknown");
    ASSERT_EQ_STR(idtype_to_str(DRONE_ID_IDTYPE_SERIAL_NUMBER), "IDTYPE_SERIAL_NUMBER", "idtype serial");
    ASSERT_EQ_STR(msg_type_to_str(MESSAGETYPE_LOCATION), "MESSAGETYPE_LOCATION", "msgtype location");
    ASSERT_EQ_STR(status_to_str(DRONE_ID_STATUS_AIRBORNE), "STATUS_AIRBORNE", "status airborne");
    ASSERT_EQ_STR(auth_type_to_str(AUTH_UAS_ID_SIGNATURE), "AUTH_UAS_ID_SIGNATURE", "auth uas sig");
}

static void test_basic_id(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_BASIC, 25, &m), DECODE_OK, "basic id decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_BASIC_ID, "basic id type");
    ASSERT_EQ_INT(m.data.basic_id.UAType, DRONE_ID_UATYPE_HELICOPTER_OR_MULTIROTOR, "basic UAType");
    ASSERT_EQ_INT(m.data.basic_id.IDType, DRONE_ID_IDTYPE_SERIAL_NUMBER, "basic IDType");
    ASSERT_EQ_STR(m.data.basic_id.UASID, "1581F5BJD248Q00A8XVX", "basic UASID");
}

static void test_location(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_LOCATION, 25, &m), DECODE_OK, "location decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_LOCATION, "location type");
    DRONE_ID_Location_data *L = &m.data.location;
    ASSERT_EQ_INT(L->Status, DRONE_ID_STATUS_AIRBORNE, "loc status");
    ASSERT_EQ_INT(L->HeightType, DRONE_ID_HEIGHT_REF_OVER_GROUND, "loc height type");
    ASSERT_NEAR(L->Direction, 215.0, 0.5, "loc direction (E/W bit)");
    ASSERT_NEAR(L->SpeedHorizontal, 12.0, 0.01, "loc speed horizontal");
    ASSERT_NEAR(L->SpeedVertical, -3.0, 0.01, "loc speed vertical (signed)");
    ASSERT_NEAR(L->Latitude, 51.4778, 1e-6, "loc latitude (LE)");
    ASSERT_NEAR(L->Longitude, -0.0014, 1e-6, "loc longitude (LE, negative)");
    ASSERT_NEAR(L->AltitudeBaro, 120.0, 0.01, "loc alt baro");
    ASSERT_NEAR(L->AltitudeGeo, 125.5, 0.01, "loc alt geo");
    ASSERT_NEAR(L->Height, 60.0, 0.01, "loc height (2-byte)");
    ASSERT_EQ_INT(L->HorizAccuracy, 11, "loc horiz accuracy");
    ASSERT_EQ_INT(L->VertAccuracy, 6, "loc vert accuracy");
    ASSERT_EQ_INT(L->BaroAccuracy, 6, "loc baro accuracy");
    ASSERT_EQ_INT(L->SpeedAccuracy, 4, "loc speed accuracy");
    ASSERT_EQ_INT(L->TSAccuracy, 2, "loc ts accuracy");
    ASSERT_NEAR(L->TimeStamp, 1234.5, 0.05, "loc timestamp (LE, /10)");
}

static void test_auth(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_AUTH, 25, &m), DECODE_OK, "auth decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_AUTH, "auth type");
    authentication_data *A = &m.data.auth;
    ASSERT_EQ_INT(A->msg_type, MESSAGETYPE_AUTH, "auth msg_type");
    ASSERT_EQ_INT(A->auth_type, AUTH_UAS_ID_SIGNATURE, "auth auth_type (high nibble)");
    ASSERT_EQ_INT(A->data_page, 0, "auth data_page (low nibble)");
    ASSERT_EQ_INT(A->last_page_idx, 2, "auth last_page_idx");
    ASSERT_EQ_INT(A->length, 63, "auth length");
    ASSERT_EQ_INT(A->timestamp, 0x12345678, "auth timestamp (LE u32)");
    ASSERT_EQ_INT(A->AuthData[0], 0x10, "auth data first byte (offset 8)");
    ASSERT_EQ_INT(A->AuthData[16], 0x20, "auth data 17th byte");
}

static void test_self_id(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_SELFID, 25, &m), DECODE_OK, "self id decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_SELF_ID, "self id type");
    ASSERT_EQ_INT(m.data.self_id.DescType, DESC_TYPE_EMERGENCY, "self id desc type");
    ASSERT_EQ_STR(m.data.self_id.desc, "Inspection Flight", "self id desc");
}

static void test_system(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_SYSTEM, 25, &m), DECODE_OK, "system decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_SYSTEM, "system type");
    sys_data *S = &m.data.system;
    ASSERT_EQ_INT(S->OperatorLocType, OP_LOCATION_TYPE_FIXED, "sys operator loc type");
    ASSERT_EQ_INT(S->ClassificationType, CLASSIFICATION_TYPE_EU, "sys classification type");
    ASSERT_NEAR(S->OperatorLatitude, 52.3, 1e-6, "sys operator latitude");
    ASSERT_NEAR(S->OperatorLongitude, 4.9, 1e-6, "sys operator longitude");
    ASSERT_EQ_INT(S->AreaCount, 1, "sys area count (u16)");
    ASSERT_EQ_INT(S->AreaRadius, 500, "sys area radius (x10)");
    ASSERT_NEAR(S->AreaCeiling, 150.0, 0.01, "sys area ceiling");
    ASSERT_NEAR(S->AreaFloor, 20.0, 0.01, "sys area floor");
    ASSERT_EQ_INT(S->CategoryEU, CATEGORY_EU_OPEN, "sys category EU (high nibble)");
    ASSERT_EQ_INT(S->ClassEU, CLASS_EU_CLASS_1, "sys class EU (low nibble)");
    ASSERT_NEAR(S->OperatorAltitudeGeo, 105.0, 0.01, "sys operator altitude geo");
    ASSERT_EQ_INT(S->Timestamp, 12345678, "sys timestamp (LE u32)");
}

static void test_operator_id(void)
{
    decoded_message_t m;
    ASSERT_EQ_INT(decode_message(PKT_OPID, 25, &m), DECODE_OK, "operator id decodes");
    ASSERT_EQ_INT(m.type, MESSAGETYPE_OPERATOR_ID, "operator id type");
    ASSERT_EQ_INT(m.data.operator_id.OperatorIdType, ODID_OPERATOR_ID, "op id type");
    ASSERT_EQ_STR(m.data.operator_id.OperatorId, "GBR-OP-12345678ABCDE", "operator id string");
}

static void test_error_paths(void)
{
    decoded_message_t m;
    uint8_t short_pkt[10] = { 0x12, 0x26, 0x23 };
    uint8_t bad_type[25]  = { 0xE0 };

    ASSERT_EQ_INT(decode_message(NULL, 25, &m), DECODE_ERR_NULL, "null packet returns a null-argument error");
    ASSERT_EQ_INT(decode_message(PKT_LOCATION, 25, NULL), DECODE_ERR_NULL, "null output buffer returns a null-argument error");
    ASSERT_EQ_INT(decode_message(short_pkt, 10, &m), DECODE_ERR_TOO_SHORT, "short packet is rejected as too short");
    ASSERT_EQ_INT(decode_message(bad_type, 25, &m), DECODE_ERR_BAD_TYPE, "invalid message type is rejected");
    ASSERT_EQ_INT(decode_message(PKT_PACK, 25, &m), DECODE_ERR_BAD_TYPE, "message pack decoded as a single message is rejected");
}

static void test_message_pack_valid(void)
{
    track_table_t table;
    track_table_init(&table);

    ASSERT_EQ_INT(decode_message_pack((uint8_t *)PKT_PACK, sizeof(PKT_PACK), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_OK, "pack decodes");
    ASSERT_EQ_INT(table.num_tracks, 1, "message pack produces exactly one track");
    ASSERT_EQ_INT(table.tracks[0].has_basic_id, 1, "pack track has basic id");
    ASSERT_EQ_INT(table.tracks[0].has_location, 1, "pack track has location");
    ASSERT_EQ_INT(table.tracks[0].has_system, 1, "pack track has system");
    ASSERT_EQ_STR(table.tracks[0].uas_id, "1581F5BJD248Q00A8XVX", "pack track uas id");
    ASSERT_NEAR(table.tracks[0].location.Latitude, 51.4778, 1e-6, "pack location latitude");
}

static void test_message_pack_errors(void)
{
    track_table_t table;

    uint8_t zero_count[3] = { 0xF2, 0x19, 0x00 };
    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack(zero_count, sizeof(zero_count), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_RANGE, "zero sub-message count is rejected as out of range");

    uint8_t big_count[3] = { 0xF2, 0x19, 0xFF };
    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack(big_count, sizeof(big_count), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_RANGE, "sub-message count of 255 is rejected as out of range");

    uint8_t bad_size[3] = { 0xF2, 0x18, 0x03 };
    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack(bad_size, sizeof(bad_size), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_RANGE, "invalid single-message size is rejected as out of range");

    uint8_t truncated[10] = { 0xF2, 0x19, 0x02, 0x02, 0x12, 0x31 };
    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack(truncated, sizeof(truncated), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_TOO_SHORT, "truncated pack is rejected as too short");

    uint8_t tiny[2] = { 0xF2, 0x19 };
    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack(tiny, sizeof(tiny), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_TOO_SHORT, "undersized pack header is rejected as too short");

    track_table_init(&table);
    ASSERT_EQ_INT(decode_message_pack((uint8_t *)PKT_LOCATION, sizeof(PKT_LOCATION), 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), DECODE_ERR_BAD_TYPE, "non-pack message is rejected");
}

static void test_jump_distance(void){
    track_t track;
    memset(&track, 0, sizeof(track));

    track.prev_location.Latitude = 51.4778;
    track.prev_location.Longitude = -0.0014;

    track.location.Latitude = 51.4788;
    track.location.Longitude = -0.0014;

    double distance_km = jump_detection(&track);

    ASSERT_NEAR(
        distance_km,
        0.111,
        0.005,
        "jump distance approximately 111 metres"
    );
}

static void test_previous_location_tracking(void){
    track_t track;
    memset(&track, 0, sizeof(track));

    decoded_message_t first = {0};
    first.type = MESSAGETYPE_LOCATION;
    first.data.location.Latitude  = 51.4778;
    first.data.location.TimeStamp = 100.0;
    decoded_message_t second = {0};
    second.type = MESSAGETYPE_LOCATION;
    second.data.location.Latitude  = 51.4788;
    second.data.location.TimeStamp = 101.0;

    track_table_update(&track, 3000, &first);
    track_table_update(&track, 3000, &second);

    ASSERT_EQ_INT(track.msg_count_location, 2, "two locations counted");
    ASSERT_NEAR(track.prev_location.Latitude,  51.4778, 1e-6, "previous latitude retained");
    ASSERT_NEAR(track.location.Latitude,       51.4788, 1e-6, "current latitude updated");
    ASSERT_NEAR(track.prev_location.TimeStamp, 100.0, 0.001, "previous ODID timestamp retained");
    ASSERT_NEAR(track.location.TimeStamp,      101.0, 0.001, "current ODID timestamp updated");
}

static void test_first_location_has_no_previous(void){
    track_t track;
    memset(&track, 0, sizeof(track));

    decoded_message_t first = {0};
    first.type = MESSAGETYPE_LOCATION;
    first.data.location.Latitude  = 51.4778;
    first.data.location.TimeStamp = 100.0;
    track_table_update(&track, 3000, &first);

    ASSERT_EQ_INT(track.msg_count_location, 1, "one location counted");
    ASSERT_NEAR(track.location.Latitude,       51.4778, 1e-6, "current latitude set");
    ASSERT_NEAR(track.prev_location.Latitude,  0.0, 1e-9, "no previous latitude yet");
    ASSERT_NEAR(track.prev_location.TimeStamp, 0.0, 1e-9, "no previous ODID timestamp yet");
    ASSERT_EQ_INT(track.prev_location_seen,    0,        "no previous receive time yet");
}

static void test_previous_location_rolls_forward(void){
    track_t track;
    memset(&track, 0, sizeof(track));
    decoded_message_t m1 = {0}, m2 = {0}, m3 = {0};
    m1.type = m2.type = m3.type = MESSAGETYPE_LOCATION;
    m1.data.location.Latitude = 51.0; m1.data.location.TimeStamp = 100.0;
    m2.data.location.Latitude = 52.0; m2.data.location.TimeStamp = 101.0;
    m3.data.location.Latitude = 53.0; m3.data.location.TimeStamp = 102.0;
    track_table_update(&track, 3000, &m1);
    track_table_update(&track, 3000, &m2);
    track_table_update(&track, 3000, &m3);

    ASSERT_EQ_INT(track.msg_count_location, 3, "three locations counted");
    ASSERT_NEAR(track.prev_location.Latitude,  52.0, 1e-6, "prev is the 2nd fix");
    ASSERT_NEAR(track.location.Latitude,       53.0, 1e-6, "current is the 3rd fix");
    ASSERT_NEAR(track.prev_location.TimeStamp, 101.0, 0.001, "prev ODID ts is the 2nd");
    ASSERT_NEAR(track.location.TimeStamp,      102.0, 0.001, "current ODID ts is the 3rd");
}



static void test_magpie_required_missing(void){
    track_t t; memset(&t, 0, sizeof t);
    t.has_basic_id = 1; t.has_system = 1; t.has_operator_id = 1;   /* no location */
    kx_result_t r = magpie_validate_track(&t, 1000, &MAGPIE_DEFAULT_THRESHOLDS);
    ASSERT_TRUE(r.rule & KX_RULE_MISSING_REQUIRED_MSG, "missing location is flagged");
    ASSERT_EQ_INT(r.severity, KX_SEVERITY_ERROR, "missing required message reports error severity");

    track_t ok; memset(&ok, 0, sizeof ok);
    ok.has_basic_id = 1; ok.has_location = 1; ok.has_system = 1; ok.has_operator_id = 1;
    ok.last_location_seen = 1000;
    kx_result_t r2 = magpie_validate_track(&ok, 1000, &MAGPIE_DEFAULT_THRESHOLDS);
    ASSERT_EQ_INT(r2.rule, KX_RULE_NONE, "complete fresh track is compliant");
}

static void test_magpie_grace_window(void){
    track_t t; memset(&t, 0, sizeof t);
    t.has_basic_id = 1; t.has_location = 1; t.has_system = 1; t.has_operator_id = 1;
    t.last_location_seen = 1000;

    kx_result_t stale = magpie_validate_track(&t, 1000 + 10, &MAGPIE_DEFAULT_THRESHOLDS);  /* 10s > 5s grace */
    ASSERT_TRUE(stale.rule & KX_RULE_NO_LOCATION_IN_GRACE, "stale location is flagged");

    kx_result_t fresh = magpie_validate_track(&t, 1000 + 2, &MAGPIE_DEFAULT_THRESHOLDS);   /* within grace */
    ASSERT_TRUE((fresh.rule & KX_RULE_NO_LOCATION_IN_GRACE) == 0, "fresh location is not flagged");
}

static void test_magpie_location_range(void){
    DRONE_ID_Location_data good; memset(&good, 0, sizeof good);
    good.Latitude = 51.0; good.Longitude = 0.0;
    good.AltitudeGeo = 100.0; good.AltitudeBaro = 100.0;
    good.TimeStamp = 10.0; good.Status = DRONE_ID_STATUS_AIRBORNE;
    ASSERT_EQ_INT(magpie_validate_location(&good).rule, KX_RULE_NONE, "valid location is compliant");

    DRONE_ID_Location_data bad = good; bad.Latitude = 200.0;   /* out of range */
    ASSERT_TRUE(magpie_validate_location(&bad).rule & KX_RULE_FIELD_OUT_OF_RANGE, "invalid latitude is flagged");

    DRONE_ID_Location_data unknown = good; unknown.TimeStamp = -1.0f;  /* legal sentinel */
    ASSERT_TRUE((magpie_validate_location(&unknown).rule & KX_RULE_FIELD_OUT_OF_RANGE) == 0,
                "unknown timestamp sentinel of negative one is not flagged");
}

static void test_magpie_basic_id(void){
    droneID_basicID_data good; memset(&good, 0, sizeof good);
    good.IDType = DRONE_ID_IDTYPE_SERIAL_NUMBER;
    good.UAType = DRONE_ID_UATYPE_HELICOPTER_OR_MULTIROTOR;
    strcpy(good.UASID, "1581F5BJD248Q00A8XVX");
    ASSERT_EQ_INT(magpie_validate_basic_id(&good).rule, KX_RULE_NONE, "valid basic id is compliant");

    droneID_basicID_data empty = good; empty.UASID[0] = '\0';
    ASSERT_TRUE(magpie_validate_basic_id(&empty).rule & KX_RULE_MISSING_REQUIRED_MSG, "empty UAS ID is flagged");

    droneID_basicID_data bad = good; bad.IDType = (DRONE_ID_idtype_t)9;  /* reserved */
    ASSERT_TRUE(magpie_validate_basic_id(&bad).rule & KX_RULE_FIELD_OUT_OF_RANGE, "reserved ID type is flagged");
}

static void test_magpie_jump(void){
    track_t fast; memset(&fast, 0, sizeof fast);
    fast.msg_count_location = 2;
    fast.prev_location.Latitude = 51.0; fast.prev_location.Longitude = 0.0;
    fast.location.Latitude      = 52.0; fast.location.Longitude      = 0.0;
    fast.prev_location_seen = 1000; fast.last_location_seen = 1001;
    ASSERT_TRUE(magpie_validate_jump(&fast, &MAGPIE_DEFAULT_THRESHOLDS).rule & KX_RULE_IMPLAUSIBLE_JUMP, "impossible speed is flagged");

    track_t slow; memset(&slow, 0, sizeof slow);
    slow.msg_count_location = 2;
    slow.prev_location.Latitude = 51.0000; slow.location.Latitude = 51.0001;
    slow.prev_location_seen = 1000; slow.last_location_seen = 1010;
    ASSERT_TRUE((magpie_validate_jump(&slow, &MAGPIE_DEFAULT_THRESHOLDS).rule & KX_RULE_IMPLAUSIBLE_JUMP) == 0, "normal move is not flagged");

    track_t single; memset(&single, 0, sizeof single);
    single.msg_count_location = 1;
    ASSERT_EQ_INT(magpie_validate_jump(&single, &MAGPIE_DEFAULT_THRESHOLDS).rule, KX_RULE_NONE, "single location fix skips the jump check");
}

static void test_magpie_reserved_bits(void){
    decoded_message_t clean; memset(&clean, 0, sizeof clean);
    ASSERT_EQ_INT(decode_message(PKT_LOCATION, 25, &clean), DECODE_OK, "clean location decodes OK");
    ASSERT_EQ_INT(clean.reserved_bits, 0, "clean location reports zero reserved bits");

    /* Location flag byte, bit 3 is reserved; setting it must still decode OK. */
    uint8_t dirty[25]; memcpy(dirty, PKT_LOCATION, 25);
    dirty[1] |= 0x08;
    decoded_message_t marked; memset(&marked, 0, sizeof marked);
    ASSERT_EQ_INT(decode_message(dirty, 25, &marked), DECODE_OK, "message with a reserved bit still decodes successfully");
    ASSERT_EQ_INT(marked.reserved_bits, 1, "reserved bit sets reserved_bits to one");

    track_t t; memset(&t, 0, sizeof t);
    t.reserved_bits_seen = 1;
    kx_result_t r = magpie_validate_reserved_bitsets(&t);
    ASSERT_TRUE(r.rule & KX_RULE_RESERVED_BITS_SET, "observed reserved bits are flagged");
    ASSERT_EQ_INT(r.severity, KX_SEVERITY_WARN, "reserved bits report warning severity");
    ASSERT_TRUE((r.rule & KX_RULE_ERROR_MASK) == 0, "reserved bits remain compliant and are not an error");

    track_t clean_t; memset(&clean_t, 0, sizeof clean_t);
    ASSERT_EQ_INT(magpie_validate_reserved_bitsets(&clean_t).rule, KX_RULE_NONE, "absence of reserved bits is not flagged");
}

static void test_magpie_counter_replay(void){
    track_t fresh; memset(&fresh, 0, sizeof fresh);
    uint8_t c = 5;
    ASSERT_EQ_INT(magpie_validate_counter_replay(&fresh, &c).rule, KX_RULE_NONE,
                  "absence of a prior counter is not flagged");

    track_t t; memset(&t, 0, sizeof t);
    t.have_counter = true;
    t.last_msg_counter = 10;

    uint8_t next = 11;
    ASSERT_EQ_INT(magpie_validate_counter_replay(&t, &next).rule, KX_RULE_NONE,
                  "normal counter increment is not flagged");

    uint8_t same = 10;
    ASSERT_TRUE(magpie_validate_counter_replay(&t, &same).rule & KX_RULE_COUNTER_REPLAY,
                "repeated counter value is flagged");

    uint8_t back = 5; /* delta = (5 - 10) mod 256 = 251, > REPLAY_BACKWARD_WINDOW */
    ASSERT_TRUE(magpie_validate_counter_replay(&t, &back).rule & KX_RULE_COUNTER_REPLAY,
                "large backward counter movement is flagged");

    uint8_t skip = 20; /* delta = 10, within REPLAY_BACKWARD_WINDOW */
    ASSERT_EQ_INT(magpie_validate_counter_replay(&t, &skip).rule, KX_RULE_NONE,
                  "modest forward gap is not flagged");

    ASSERT_EQ_INT(magpie_validate_counter_replay(&t, NULL).rule, KX_RULE_NONE,
                  "absence of a new counter is not flagged");
}

static void test_magpie_validate_composed(void){
    /* fully compliant track + valid location message -> 0 */
    track_t t; memset(&t, 0, sizeof t);
    t.has_basic_id = 1; t.has_location = 1; t.has_system = 1; t.has_operator_id = 1;
    t.last_location_seen = 5000; t.msg_count_location = 1;   /* <2 -> jump skipped */
    decoded_message_t msg; memset(&msg, 0, sizeof msg);
    msg.type = MESSAGETYPE_LOCATION;
    msg.data.location.Latitude = 51.0; msg.data.location.AltitudeGeo = 100.0;
    msg.data.location.AltitudeBaro = 100.0; msg.data.location.TimeStamp = 10.0;
    msg.data.location.Status = DRONE_ID_STATUS_AIRBORNE;
    ASSERT_EQ_INT(magpie_validate(&t, &msg, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL), 0, "compliant track and message yield zero flags");

    /* incomplete track -> at least the missing-required bit set */
    track_t bad; memset(&bad, 0, sizeof bad);
    bad.has_basic_id = 1;   /* missing location/system/operator */
    uint32_t flags = magpie_validate(&bad, NULL, 9999, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL);
    ASSERT_TRUE(flags & KX_RULE_MISSING_REQUIRED_MSG, "incomplete track is flagged by magpie_validate");
}

static void test_output_json(void){
    track_t t; memset(&t, 0, sizeof t);
    strcpy(t.uas_id, "1581F5BJD248Q00A8XVX");
    t.has_operator_id = 1;
    strcpy(t.operator_id.OperatorId, "GBR-OP-12345678ABCDE");
    t.location.Latitude = 52.6738; t.location.Longitude = -8.626;
    t.location.AltitudeGeo = 40.5; t.location.AltitudeBaro = 40.5;
    t.location.SpeedHorizontal = 10.0; t.location.Direction = 74.0;
    t.location.TimeStamp = 12.3;
    t.verdict.compliant = true; t.verdict.flags = 0;

    char buf[512];
    int n = track_to_json(&t, buf, sizeof buf);
    ASSERT_TRUE(n > 0, "serialise returns bytes written");
    ASSERT_TRUE(strstr(buf, "\"uas_id\":\"1581F5BJD248Q00A8XVX\"") != NULL, "uas_id present");
    ASSERT_TRUE(strstr(buf, "\"compliant\":true") != NULL, "compliant true present");
    ASSERT_TRUE(strstr(buf, "\"schema_version\":1") != NULL, "schema version present");

    /* Timestamp -1 sentinel -> JSON null, not -1.0 */
    t.location.TimeStamp = -1.0f;
    track_to_json(&t, buf, sizeof buf);
    ASSERT_TRUE(strstr(buf, "\"timestamp_s\":null") != NULL, "unknown timestamp serialises as null");

    /* Untrusted string with a quote must be escaped, not break the JSON */
    strcpy(t.uas_id, "bad\"id");
    track_to_json(&t, buf, sizeof buf);
    ASSERT_TRUE(strstr(buf, "bad\\\"id") != NULL, "embedded quote escaped");

    /* Buffer too small -> truncation reported as -2 */
    char tiny[16];
    ASSERT_EQ_INT(track_to_json(&t, tiny, sizeof tiny), -2, "undersized buffer reports a truncation error");

    /* NULL args -> -1 */
    ASSERT_EQ_INT(track_to_json(NULL, buf, sizeof buf), -1, "null track returns an error code");
}

/* Connect a blocking client socket to the server's Unix socket path. */
static int connect_client(const char *path){
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) == -1){
        close(fd);
        return -1;
    }
    return fd;
}

static void test_server_feed(void){
    const char *path = "/tmp/korax_test.sock";
    server_t server;
    ASSERT_EQ_INT(server_init(&server, path), 0, "server_init succeeds");

    /* one live track, so the snapshot on connect has content */
    track_table_t table; memset(&table, 0, sizeof table);
    table.num_tracks = 1;
    strcpy(table.tracks[0].uas_id, "TESTDRONE123");
    table.tracks[0].verdict.compliant = true;

    char buf[1024];
    ssize_t n;

    /* client 1 connects; server accepts -> hello + snapshot */
    int c1 = connect_client(path);
    ASSERT_TRUE(c1 >= 0, "client 1 connects");
    ASSERT_EQ_INT(server_accept(&server, &table), 0, "accept client 1");
    n = read(c1, buf, sizeof buf - 1);
    ASSERT_TRUE(n > 0, "client 1 receives data");
    buf[(n > 0) ? (size_t)n : 0] = '\0';
    ASSERT_TRUE(strstr(buf, "\"event\":\"hello\"") != NULL, "client 1 gets hello");
    ASSERT_TRUE(strstr(buf, "\"event\":\"track_update\"") != NULL, "client 1 gets snapshot");
    ASSERT_TRUE(strstr(buf, "TESTDRONE123") != NULL, "snapshot carries the track");

    /* client 2 connects; server accepts -> its own hello + snapshot */
    int c2 = connect_client(path);
    ASSERT_TRUE(c2 >= 0, "client 2 connects");
    ASSERT_EQ_INT(server_accept(&server, &table), 0, "accept client 2");
    n = read(c2, buf, sizeof buf - 1);
    ASSERT_TRUE(n > 0, "client 2 receives data");
    buf[(n > 0) ? (size_t)n : 0] = '\0';
    ASSERT_TRUE(strstr(buf, "\"event\":\"hello\"") != NULL, "client 2 gets hello");

    /* broadcast reaches BOTH clients */
    const char *line = "{\"event\":\"track_expired\",\"uas_id\":\"TESTDRONE123\"}\n";
    ASSERT_EQ_INT(server_broadcast(&server, line, strlen(line)), 2, "broadcast delivered to 2 clients");
    n = read(c1, buf, sizeof buf - 1);
    buf[(n > 0) ? (size_t)n : 0] = '\0';
    ASSERT_TRUE(strstr(buf, "track_expired") != NULL, "client 1 receives broadcast");
    n = read(c2, buf, sizeof buf - 1);
    buf[(n > 0) ? (size_t)n : 0] = '\0';
    ASSERT_TRUE(strstr(buf, "track_expired") != NULL, "client 2 receives broadcast");

    close(c1);
    close(c2);
    server_close(&server);
}

static void test_config(void){
    korax_config_t cfg;

    ASSERT_EQ_INT(config_defaults(&cfg), 0, "config_defaults succeeds");
    ASSERT_EQ_INT(cfg.expiry_seconds, 10, "default expiry_seconds is 10");
    ASSERT_EQ_INT(cfg.thresholds.grace_seconds, 5, "default grace_seconds is 5");
    ASSERT_TRUE(cfg.thresholds.max_speed_kmh == 150.0, "default max_speed_kmh is 150");
    ASSERT_EQ_INT(cfg.log_level, 2, "default log_level is 2");
    ASSERT_TRUE(strcmp(cfg.socket_path, KX_DEFAULT_SOCKET) == 0, "default socket path");

    /* precedence: file overrides default, then CLI overrides file */
    const char *path = "/tmp/korax_test.conf";
    FILE *f = fopen(path, "w");
    ASSERT_TRUE(f != NULL, "temp config opens for write");
    fputs("[tracks]\nexpiry_seconds = 20\n", f);
    fclose(f);
    ASSERT_EQ_INT(config_load_file(&cfg, path), 0, "config_load_file succeeds");
    ASSERT_EQ_INT(cfg.expiry_seconds, 20, "file overrides default (20)");

    char *argv[] = { "koraxd", "--expiry", "30", NULL };
    optind = 1;                                  /* reset getopt scan state */
    ASSERT_EQ_INT(config_apply_cli(&cfg, 3, argv), 0, "config_apply_cli succeeds");
    ASSERT_EQ_INT(cfg.expiry_seconds, 30, "CLI overrides file (30)");

    ASSERT_EQ_INT(config_load_file(&cfg, "/tmp/korax_does_not_exist.conf"), 0,
                  "missing config file is not an error and current defaults are retained");

    f = fopen(path, "w");
    fputs("[tracks]\nnonsense_key = 5\n", f);
    fclose(f);
    ASSERT_TRUE(config_load_file(&cfg, path) != 0, "unknown configuration key is rejected as an error");

    remove(path);
}

/* Bug 12: each rule gets a failing and a passing case, applied to a fresh
 * defaults struct. Driving the struct directly covers both file and CLI,
 * since both end in the same fields. X(name, mutation, expect_ok). */
#define VALIDATE_CASES(X) \
    X(defaults_pass,          (void)c,                                                         1) \
    X(expiry_zero,            c->expiry_seconds = 0,                                           0) \
    X(expiry_negative,        c->expiry_seconds = -1,                                          0) \
    X(expiry_over_max,        c->expiry_seconds = KX_MAX_EXPIRY_SECONDS + 1,                   0) \
    X(expiry_ok,              c->expiry_seconds = 30,                                          1) \
    X(grace_negative,         c->thresholds.grace_seconds = -1,                                0) \
    X(grace_over_expiry,      (c->expiry_seconds = 10, c->thresholds.grace_seconds = 11),      0) \
    X(grace_equal_expiry,     (c->expiry_seconds = 10, c->thresholds.grace_seconds = 10),      1) \
    X(speed_zero,             c->thresholds.max_speed_kmh = 0.0,                               0) \
    X(speed_nan,              c->thresholds.max_speed_kmh = NAN,                               0) \
    X(speed_over_hard,        c->thresholds.max_speed_kmh = KX_HARD_MAX_SPEED_KMH + 1.0,       0) \
    X(speed_loosened,         c->thresholds.max_speed_kmh = 300.0,                             1) \
    X(broadcast_zero,         c->thresholds.min_broadcast_hz = 0.0,                            0) \
    X(broadcast_over_hard,    c->thresholds.min_broadcast_hz = 3.0,                            0) \
    X(broadcast_loosened,     c->thresholds.min_broadcast_hz = 0.2,                            1) \
    X(climb_zero,             c->thresholds.max_climb_ms = 0.0f,                               0) \
    X(climb_inf,              c->thresholds.max_climb_ms = INFINITY,                           0) \
    X(climb_loosened,         c->thresholds.max_climb_ms = 40.0f,                              1) \
    X(churn_zero,             c->thresholds.id_churn_limit = 0,                                0) \
    X(churn_loosened,         c->thresholds.id_churn_limit = 5,                                1) \
    X(teleport_not_above_spd, c->thresholds.teleport_threshold = 150.0,                        0) \
    X(teleport_ok,            c->thresholds.teleport_threshold = 6000.0,                       1) \
    X(op_dist_zero,           c->thresholds.max_operator_distance_km = 0.0,                    0) \
    X(op_dist_loosened,       c->thresholds.max_operator_distance_km = 20.0,                   1) \
    X(floor_at_invalid,       c->thresholds.altitude_floor_m = (float)INV_ALT,                 0) \
    X(floor_not_below_max,    (c->thresholds.altitude_floor_m = 100.0f,                          \
                               c->thresholds.max_altitude_m = 100.0f),                         0) \
    X(max_alt_over_limit,     c->thresholds.max_altitude_m = KX_MAX_ALT + 1.0f,                0) \
    X(floor_ok,               c->thresholds.altitude_floor_m = -100.0f,                        1) \
    X(log_level_negative,     c->log_level = -1,                                               0) \
    X(log_level_too_high,     c->log_level = MAX_LOG_LEVEL + 1,                                0) \
    X(log_level_debug,        c->log_level = MAX_LOG_LEVEL,                                    1) \
    X(qos_too_high,           c->mqtt_qos = KX_MAX_MQTT_QOS + 1,                               0) \
    X(qos_ok,                 c->mqtt_qos = KX_MAX_MQTT_QOS,                                   1) \
    X(sensor_origin,          (c->thresholds.has_sensor_pos = true,                              \
                               c->thresholds.sensor_lat = 0.0, c->thresholds.sensor_lon = 0.0), 0) \
    X(sensor_on_equator,      (c->thresholds.has_sensor_pos = true,                              \
                               c->thresholds.sensor_lat = 0.0, c->thresholds.sensor_lon = 32.5), 1) \
    X(sensor_on_greenwich,    (c->thresholds.has_sensor_pos = true,                              \
                               c->thresholds.sensor_lat = 51.48, c->thresholds.sensor_lon = 0.0), 1) \
    X(sensor_lat_out_of_range,c->thresholds.sensor_lat = 91.0,                                 0) \
    X(sensor_lon_nan,         c->thresholds.sensor_lon = NAN,                                  0) \
    X(export_max_zero,      c->export_max_mb = 0,                                              0) \
    X(export_max_over_hard, c->export_max_mb = 1025,                                            0) \
    X(export_max_min_ok,    c->export_max_mb = 1,                                               1) \
    X(export_max_hard_ok,   c->export_max_mb = 1024,                                            1)

#define X_SETTER(name, mutation, ok) static void set_##name(korax_config_t *c){ mutation; }
VALIDATE_CASES(X_SETTER)
#undef X_SETTER

static void test_config_validate(void){
    static const struct {
        const char *name;
        void (*mutate)(korax_config_t *);
        int expect_ok;
    } cases[] = {
#define X_ROW(name, mutation, ok) { #name, set_##name, ok },
        VALIDATE_CASES(X_ROW)
#undef X_ROW
    };

    ASSERT_TRUE(config_validate(NULL) != 0, "config_validate(NULL) is rejected");
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++){
        korax_config_t cfg;
        config_defaults(&cfg);
        cases[i].mutate(&cfg);
        int ok = (config_validate(&cfg) == 0);
        if (ok != cases[i].expect_ok)
            printf("  validate case '%s': expected %s\n", cases[i].name, cases[i].expect_ok ? "pass" : "fail");
        ASSERT_EQ_INT(ok, cases[i].expect_ok, "config_validate table case");
    }
}

static int run_cli(korax_config_t *cfg, char *flag, char *value){
    char *argv[] = { "koraxd", flag, value, NULL };
    optind = 0;   /* glibc: 0 fully resets getopt state, including nextchar */
    return config_apply_cli(cfg, 3, argv);
}

static void test_config_cli(void){
    korax_config_t cfg;

    /* Parses, but config_validate rejects (ticket acceptance criteria). */
    config_defaults(&cfg);
    ASSERT_EQ_INT(run_cli(&cfg, "-l", "-1"), 0, "-l -1 parses");
    ASSERT_TRUE(config_validate(&cfg) != 0, "-l -1 rejected by validate");

    config_defaults(&cfg);
    ASSERT_EQ_INT(run_cli(&cfg, "-j", "0"), 0, "-j 0 parses");
    ASSERT_TRUE(config_validate(&cfg) != 0, "-j 0 rejected by validate");

    /* Rejected at parse time, and the field is left untouched. */
    config_defaults(&cfg);
    ASSERT_TRUE(run_cli(&cfg, "-e", "abc") != 0, "non-numeric -e rejected");
    ASSERT_EQ_INT(cfg.expiry_seconds, EXPIRY_SECONDS, "rejected -e leaves expiry unchanged");
    ASSERT_TRUE(run_cli(&cfg, "-e", "10abc") != 0, "trailing junk on -e rejected");
    ASSERT_TRUE(run_cli(&cfg, "-e", "") != 0, "empty -e rejected");
    ASSERT_TRUE(run_cli(&cfg, "-e", "99999999999999999999") != 0, "overflowing -e rejected");
    ASSERT_TRUE(run_cli(&cfg, "-m", "nan") != 0, "-m nan rejected");
    ASSERT_TRUE(run_cli(&cfg, "-j", "inf") != 0, "-j inf rejected");
    ASSERT_TRUE(run_cli(&cfg, "-x", "maybe") != 0, "non-boolean -x rejected");

    /* -x accepts true/1 (regression: was parsed as int). */
    config_defaults(&cfg);
    ASSERT_EQ_INT(run_cli(&cfg, "-x", "true"), 0, "-x true parses");
    ASSERT_TRUE(cfg.thresholds.has_sensor_pos, "-x true sets has_sensor_pos");

    /* Regression: -j used to write a double through float*, clobbering the
     * neighbouring altitude_floor_m. */
    config_defaults(&cfg);
    float floor_before = cfg.thresholds.altitude_floor_m;
    ASSERT_EQ_INT(run_cli(&cfg, "-j", "10"), 0, "-j 10 parses");
    ASSERT_NEAR(cfg.thresholds.max_climb_ms, 10.0, 1e-6, "-j 10 sets max_climb_ms");
    ASSERT_NEAR(cfg.thresholds.altitude_floor_m, floor_before, 1e-6, "-j leaves altitude_floor_m intact");
}

static void test_config_file_sensor_equator(void){
    korax_config_t cfg;
    config_defaults(&cfg);
    const char *path = "/tmp/korax_test_sensor.conf";
    FILE *f = fopen(path, "w");
    ASSERT_TRUE(f != NULL, "temp sensor config opens for write");
    if (f == NULL) return;
    fputs("[validator]\nhas_sensor_pos = true\nsensor_lat = 0.0\nsensor_lon = 32.5\n", f);
    fclose(f);
    ASSERT_EQ_INT(config_load_file(&cfg, path), 0, "file: sensor on the equator loads");
    ASSERT_EQ_INT(config_validate(&cfg), 0, "file: sensor on the equator validates");
    remove(path);
}

static void test_logging(void){
    log_set_level(LOG_INFO);
    ASSERT_TRUE(log_enabled(LOG_ERROR),  "ERROR enabled at INFO threshold");
    ASSERT_TRUE(log_enabled(LOG_WARN),   "WARN enabled at INFO threshold");
    ASSERT_TRUE(log_enabled(LOG_INFO),   "INFO enabled at INFO threshold");
    ASSERT_TRUE(!log_enabled(LOG_DEBUG), "DEBUG suppressed at INFO threshold");

    log_set_level(LOG_ERROR);
    ASSERT_TRUE(log_enabled(LOG_ERROR),  "ERROR enabled at ERROR threshold");
    ASSERT_TRUE(!log_enabled(LOG_WARN),  "WARN suppressed at ERROR threshold");
    ASSERT_TRUE(!log_enabled(LOG_DEBUG), "DEBUG suppressed at ERROR threshold");

    time_t t0 = 100000;
    int emitted = 0;
    for (int i = 0; i < 500; i++)
        emitted += log_decode_failure(t0);      /* all in the same instant */
    ASSERT_EQ_INT(emitted, 0, "flood within one window produces no output");
    ASSERT_EQ_INT(log_decode_failure(t0 + 10), 1, "after the interval elapses, exactly one summary line is emitted");
    ASSERT_EQ_INT(log_decode_failure(t0 + 10), 0, "window following a flush resumes counting with no output");
}

static void test_pack_multi_drone(void){
    /* A Message Pack carrying two Basic ID sub-messages for two different
     * drones. The second drone lands on track index 1, which the old
     * `!= 0` check mistook for an error and truncated the pack (KAN-73). */
    uint8_t pack[3 + 2 * RID_MSG_SIZE];
    memset(pack, 0, sizeof pack);
    pack[0] = (uint8_t)((MESSAGETYPE_PACKED << 4) | 0x02);  /* pack, version 2   */
    pack[1] = RID_MSG_SIZE;                                 /* single msg size 25 */
    pack[2] = 2;                                            /* two sub-messages   */

    uint8_t *a = pack + 3;                                  /* drone A basic id   */
    a[0] = (uint8_t)((MESSAGETYPE_BASIC_ID << 4) | 0x02);
    a[1] = 0x12;                                            /* IDType=1, UAType=2 */
    memset(&a[2], 'A', 20);

    uint8_t *b = pack + 3 + RID_MSG_SIZE;                   /* drone B basic id   */
    b[0] = (uint8_t)((MESSAGETYPE_BASIC_ID << 4) | 0x02);
    b[1] = 0x12;
    memset(&b[2], 'B', 20);

    track_table_t table;
    track_table_init(&table);

    ASSERT_EQ_INT(decode_message_pack(pack, sizeof pack, 3000, &table, &MAGPIE_DEFAULT_THRESHOLDS), 0, "multi-drone pack decodes");
    ASSERT_EQ_INT(table.num_tracks, 2, "both sub-messages produce two tracks, second message not dropped");
    ASSERT_TRUE(find_track(&table, "AAAAAAAAAAAAAAAAAAAA") >= 0, "drone A tracked");
    ASSERT_TRUE(find_track(&table, "BBBBBBBBBBBBBBBBBBBB") >= 0, "drone B tracked");
}

static void test_magpie_config_thresholds(void){
    track_t t; memset(&t, 0, sizeof t);
    t.msg_count_location = 2;
    t.prev_location.Latitude = 51.0000; t.location.Latitude = 51.0005;  /* ~55 m */
    t.prev_location_seen = 1000; t.last_location_seen = 1010;           /* over 10 s */

    magpie_thresholds_t loose  = { .grace_seconds = 5, .max_speed_kmh = 150.0 };   /* 150 km/h cap */
    magpie_thresholds_t strict = { .grace_seconds = 5, .max_speed_kmh = 5.0  };     /* 5 km/h cap   */

    ASSERT_TRUE((magpie_validate_jump(&t, &loose).rule  & KX_RULE_IMPLAUSIBLE_JUMP) == 0,
                "20 km/h move OK under 150 km/h cap");
    ASSERT_TRUE(magpie_validate_jump(&t, &strict).rule & KX_RULE_IMPLAUSIBLE_JUMP,
                "same move flagged under 5 km/h cap (config changes verdict)");
}

static void count_expired_cb(const track_t *track, void *user_data){
    (void)track;
    (*(int *)user_data)++;
}

static void test_expiry(void){
    track_table_t table;
    track_table_init(&table);

    int a = track_table_create(&table, 3000, "EXPIREDRONE0");
    int b = track_table_create(&table, 3000, "EXPIREDRONE1");
    int c = track_table_create(&table, 3000, "FRESHDRONE2");
    ASSERT_TRUE(a >= 0 && b >= 0 && c >= 0, "three tracks created");

    table.tracks[a].last_seen = 1000;   /* stale */
    table.tracks[b].last_seen = 1000;   /* stale */
    table.tracks[c].last_seen = 1030;   /* fresh (within 60s of now) */

    int expired = 0;
    int removed = track_table_expire(&table, 1061, 60, count_expired_cb, &expired);

    ASSERT_EQ_INT(removed, 2, "two stale tracks removed");
    ASSERT_EQ_INT(expired, 2, "expiry callback fired once per removed track");
    ASSERT_EQ_INT(table.num_tracks, 1, "one fresh track remains");
    ASSERT_TRUE(find_track(&table, "FRESHDRONE2") >= 0, "fresh track survived");
    ASSERT_EQ_INT(find_track(&table, "EXPIREDRONE0"), TRACK_NOT_FOUND, "stale track gone");

    /* boundary: exactly at the timeout is NOT removed (now - last_seen == expiry) */
    track_table_init(&table);
    int d = track_table_create(&table, 3000, "BOUNDARY");
    table.tracks[d].last_seen = 1000;
    ASSERT_EQ_INT(track_table_expire(&table, 1060, 60, NULL, NULL), 0, "track at the exact timeout boundary is not removed");
}

static void test_find_by_mac(void){
    track_table_t table;
    track_table_init(&table);

    uint8_t mac_a[6]    = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    uint8_t mac_b[6]    = {0x11, 0x22, 0x33, 0x44, 0x55, 0x67};  /* differs only in last byte */
    uint8_t mac_none[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

    ASSERT_EQ_INT(find_track_by_mac(&table, mac_a), TRACK_NOT_FOUND, "empty table returns not-found");

    int a = track_table_create(&table, 3000, "MACDRONE_A");
    int b = track_table_create(&table, 3000, "MACDRONE_B");
    memcpy(table.tracks[a].source_mac, mac_a, 6);
    memcpy(table.tracks[b].source_mac, mac_b, 6);

    ASSERT_EQ_INT(find_track_by_mac(&table, mac_a), a, "mac_a resolves to track a");
    ASSERT_EQ_INT(find_track_by_mac(&table, mac_b), b, "mac_b, differing only in the last byte, resolves to track b");
    ASSERT_EQ_INT(find_track_by_mac(&table, mac_none), TRACK_NOT_FOUND, "unknown MAC address returns not-found");
}

/* Golden-verdict regression: fixed inputs + fixed ruleset version must yield
 * byte-identical verdicts and serialisation. If any of these change, the
 * on-the-wire validation contract has changed and the break is intentional. */
static void test_golden_verdict(void){
    track_t ok; memset(&ok, 0, sizeof ok);
    ok.has_basic_id = 1; ok.has_location = 1; ok.has_system = 1; ok.has_operator_id = 1;
    ok.last_location_seen = 5000; ok.msg_count_location = 1;
    kx_verdict_t v_ok = magpie_evaluate(&ok, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(v_ok.flags, KX_RULE_NONE, "golden: compliant track reports zero flags");
    ASSERT_TRUE(v_ok.compliant, "golden: compliant track reports compliant true");
    ASSERT_EQ_INT(v_ok.finding_count, 0, "golden: compliant track reports no findings");
    ASSERT_EQ_INT(v_ok.ruleset_version, KX_RULESET_VERSION, "golden: ruleset version stamped");

    track_t miss; memset(&miss, 0, sizeof miss);
    miss.has_basic_id = 1;   /* no location / system / operator */
    kx_verdict_t v_miss = magpie_evaluate(&miss, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(v_miss.flags, KX_RULE_MISSING_REQUIRED_MSG, "golden: incomplete track reports exactly the missing-required-message flag");
    ASSERT_TRUE(!v_miss.compliant, "golden: incomplete track is not compliant");
    ASSERT_EQ_INT(v_miss.finding_count, 1, "golden: incomplete track reports exactly one finding");
    ASSERT_EQ_INT(v_miss.findings[0].rule, KX_RULE_MISSING_REQUIRED_MSG, "golden: finding rule id");
    ASSERT_EQ_INT(v_miss.findings[0].severity, KX_SEVERITY_ERROR, "golden: finding severity ERROR");

    track_t res; memset(&res, 0, sizeof res);
    res.has_basic_id = 1; res.has_location = 1; res.has_system = 1; res.has_operator_id = 1;
    res.last_location_seen = 5000; res.msg_count_location = 1; res.reserved_bits_seen = 1;
    kx_verdict_t v_res = magpie_evaluate(&res, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(v_res.flags, KX_RULE_RESERVED_BITS_SET, "golden: reserved bits report exactly the reserved-bits flag");
    ASSERT_TRUE(v_res.compliant, "golden: reserved-bits warning remains compliant");
    ASSERT_EQ_INT(v_res.finding_count, 1, "golden: reserved bits report exactly one finding");
    ASSERT_EQ_INT(v_res.findings[0].severity, KX_SEVERITY_WARN, "golden: reserved severity WARN");

    kx_verdict_t again = magpie_evaluate(&miss, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(again.flags, v_miss.flags, "golden: deterministic flags");
    ASSERT_EQ_INT(again.finding_count, v_miss.finding_count, "golden: deterministic finding_count");
    ASSERT_TRUE(again.compliant == v_miss.compliant, "golden: deterministic compliant");

    track_t jt; memset(&jt, 0, sizeof jt);
    jt.has_basic_id = 1;   /* incomplete -> MISSING_REQUIRED_MSG */
    strcpy(jt.uas_id, "GOLDEN-0001");
    kx_verdict_t jv = magpie_evaluate(&jt, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    jt.verdict = jv;

    char buf[1024];
    int n = track_to_json(&jt, buf, sizeof buf);
    ASSERT_TRUE(n > 0, "golden: track serialises");
    const char *golden =
        "\"validation\":{\"compliant\":false,\"ruleset_version\":2,\"flags\":1,"
        "\"findings\":[{\"rule\":\"missing_required_msg\",\"severity\":\"error\","
        "\"field\":\"track\",\"reg\":\"EU 2019/945\","
        "\"detail\":\"a required message type is missing\"}]}";
    ASSERT_TRUE(strstr(buf, golden) != NULL, "golden: validation block byte-exact");

    track_t churn; memset(&churn, 0, sizeof churn);
    churn.has_basic_id = 1; churn.has_location = 1; churn.has_system = 1; churn.has_operator_id = 1;
    churn.last_location_seen = 5000; churn.msg_count_location = 1;
    churn.id_change_count = 2;   /* >= KX_ID_CHURN_LIMIT */
    kx_verdict_t v_churn = magpie_evaluate(&churn, NULL, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(v_churn.flags, KX_RULE_ID_CHURN, "golden: id churn reports exactly the id-churn flag");
    ASSERT_TRUE(v_churn.compliant, "golden: id churn warning remains compliant");
    ASSERT_EQ_INT(v_churn.finding_count, 1, "golden: id churn reports exactly one finding");
    ASSERT_EQ_INT(v_churn.findings[0].severity, KX_SEVERITY_WARN, "golden: id churn severity WARN");
}

/* ---- BLE extraction / MAC keying / data-plumbing ---- */
/* Wrap a 25-byte ODID payload in a spec-shaped BLE Service Data advert:
   [len][0x16][FA FF = 0xFFFA][0x0D app][counter][25-byte payload]. */
static ble_adv_frame_t make_ble_frame(const uint8_t payload[25], const uint8_t mac[6],
                                      uint8_t counter, int8_t rssi){
    ble_adv_frame_t f;
    memset(&f, 0, sizeof f);
    f.adv_data[0] = 30;                              /* AD length after this byte */
    f.adv_data[1] = BLE_AD_TYPE_SERVICE_DATA_16BIT;  /* 0x16 */
    f.adv_data[2] = 0xFA;                            /* UUID 0xFFFA, little-endian */
    f.adv_data[3] = 0xFF;
    f.adv_data[4] = ODID_APP_CODE;                   /* 0x0D */
    f.adv_data[5] = counter;
    memcpy(&f.adv_data[6], payload, 25);
    f.adv_len   = 31;
    memcpy(f.source_mac, mac, 6);
    f.rssi_dbm  = rssi;
    return f;
}

static void test_ble_extraction(void){
    uint8_t mac[6] = {0,0,0,0,0,0xAA};
    ble_adv_frame_t f = make_ble_frame(PKT_BASIC, mac, 0x2A, -55);
    uint8_t out[RID_MSG_SIZE]; uint8_t counter = 0;
    ASSERT_EQ_INT(ble_rid_extraction(&f, out, &counter), 0, "valid ODID advert extracts OK");
    ASSERT_EQ_INT(memcmp(out, PKT_BASIC, 25), 0, "extracted payload matches");
    ASSERT_EQ_INT(counter, 0x2A, "counter byte (offset +5) extracted");

    ble_adv_frame_t bad = f;
    bad.adv_data[2] = 0xFB;   /* UUID 0xFFFB -> not Remote ID */
    ASSERT_EQ_INT(ble_rid_extraction(&bad, out, &counter), BLE_ADV_ERR,
                  "non-ODID service data rejected");
}

static void test_create_by_mac(void){
    track_table_t table; track_table_init(&table);
    uint8_t mac[6] = {0x11,0x22,0x33,0x44,0x55,0x66};
    int idx = track_table_create_by_source_mac(&table, 3000, mac);
    ASSERT_TRUE(idx >= 0, "create_by_mac returns an index");
    ASSERT_EQ_INT(table.num_tracks, 1, "num_tracks incremented");
    ASSERT_EQ_INT(memcmp(table.tracks[idx].source_mac, mac, 6), 0, "all 6 MAC bytes copied");
}

static void test_mac_multi_drone(void){
    track_table_t table; track_table_init(&table);
    uint8_t macA[6] = {0,0,0,0,0,0xAA};
    uint8_t macB[6] = {0,0,0,0,0,0xBB};

    /* two Basic IDs (same UAS ID) from two MACs must key to two tracks */
    ble_adv_frame_t ba = make_ble_frame(PKT_BASIC, macA, 1, -50);
    ble_adv_frame_t bb = make_ble_frame(PKT_BASIC, macB, 1, -60);
    process_ble_frame(&ba, 5000, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    process_ble_frame(&bb, 5000, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_EQ_INT(table.num_tracks, 2, "two distinct MAC addresses produce two tracks, keyed by MAC rather than UAS ID");

    /* a Location from macA must attach to macA's track only, not blindly tracks[0] */
    ble_adv_frame_t la = make_ble_frame(PKT_LOCATION, macA, 2, -50);
    process_ble_frame(&la, 5000, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    int a = find_track_by_mac(&table, macA);
    int b = find_track_by_mac(&table, macB);
    ASSERT_TRUE(a >= 0 && b >= 0, "both MAC tracks present");
    ASSERT_TRUE(table.tracks[a].has_location, "location routed to macA's track");
    ASSERT_TRUE(!table.tracks[b].has_location, "macB's track did NOT receive it");
}

static void test_ble_frame_plumbing(void){
    track_table_t table; track_table_init(&table);
    uint8_t mac[6] = {0,0,0,0,0,0xCC};
    ble_adv_frame_t f = make_ble_frame(PKT_BASIC, mac, 0x2A, -73);
    process_ble_frame(&f, 5000, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    int idx = find_track_by_mac(&table, mac);
    ASSERT_TRUE(idx >= 0, "track created from BLE frame");
    ASSERT_EQ_INT(table.tracks[idx].last_rssi_dbm, -73, "RSSI carried onto the track");
    ASSERT_EQ_INT(table.tracks[idx].last_msg_counter, 0x2A, "counter carried onto the track");
    ASSERT_EQ_INT(table.tracks[idx].head, 1, "arrival ring buffer advanced once");
}

static void test_ble_counter_replay_end_to_end(void){
    track_table_t table; track_table_init(&table);
    uint8_t mac[6] = {0,0,0,0,0,0xDD};

    ble_adv_frame_t f1 = make_ble_frame(PKT_BASIC, mac, 1, -50);
    int idx = process_ble_frame(&f1, 5000, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_TRUE(idx >= 0, "first frame creates the track");
    ASSERT_TRUE((table.tracks[idx].verdict.flags & KX_RULE_COUNTER_REPLAY) == 0,
                "first frame received reports no replay flag, since there is nothing to compare against");

    /* second frame with an advanced counter -> still clean */
    ble_adv_frame_t f2 = make_ble_frame(PKT_BASIC, mac, 2, -50);
    process_ble_frame(&f2, 5001, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_TRUE((table.tracks[idx].verdict.flags & KX_RULE_COUNTER_REPLAY) == 0,
                "normal counter increment over BLE reports no replay flag");

    /* replay the same counter value seen last time */
    ble_adv_frame_t f3 = make_ble_frame(PKT_BASIC, mac, 2, -50);
    process_ble_frame(&f3, 5002, &table, &MAGPIE_DEFAULT_THRESHOLDS, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_TRUE(table.tracks[idx].verdict.flags & KX_RULE_COUNTER_REPLAY,
                "repeated counter over BLE is flagged end to end");
}

/* Regression: the pipeline must store Magpie's full verdict on the track.
   An earlier change added track_t.verdict but never wrote it, so every
   exported verdict read as all-zero. */
static void test_pipeline_stores_verdict(void){
    track_table_t table; track_table_init(&table);
    decoded_message_t msg; memset(&msg, 0, sizeof msg);
    ASSERT_EQ_INT(decode_message(PKT_BASIC, 25, &msg), DECODE_OK, "pipeline verdict: basic ID decodes");

    /* replay path (frame == NULL): Basic ID alone -> MISSING_REQUIRED_MSG */
    int idx = process_decoded_message(&table, &msg, 5000, &MAGPIE_DEFAULT_THRESHOLDS, NULL, NULL, &MAGPIE_DEFAULT_PROFILE);
    ASSERT_TRUE(idx >= 0, "pipeline verdict: track created");
    if (idx < 0) return;

    const kx_verdict_t *v = &table.tracks[idx].verdict;
    ASSERT_TRUE(v->flags & KX_RULE_MISSING_REQUIRED_MSG, "pipeline verdict: flags stored on the track");
    ASSERT_TRUE(!v->compliant, "pipeline verdict: compliant stored on the track");
    ASSERT_EQ_INT(v->ruleset_version, KX_RULESET_VERSION, "pipeline verdict: ruleset_version stored on the track");
    ASSERT_TRUE(v->finding_count >= 1, "pipeline verdict: finding_count stored on the track");
    ASSERT_EQ_INT(v->findings[0].rule, KX_RULE_MISSING_REQUIRED_MSG, "pipeline verdict: findings stored on the track");
    ASSERT_EQ_INT(v->findings[0].severity, KX_SEVERITY_ERROR, "pipeline verdict: finding severity stored on the track");
}

/* Regression (#7): the UAS ID is radio-supplied, so the track_expired event
   must escape it. Unescaped, a broadcast ID such as  A","uas_id":"B  forged
   fields and a newline split the NDJSON stream. */
static void test_track_expired_escapes_uas_id(void){
    track_t t; memset(&t, 0, sizeof t);
    strcpy(t.uas_id, "A\"\\\nB");                     /* A " \ <newline> B */
    char line[256];
    int len = track_expired_to_json(&t, line, sizeof line);
    ASSERT_TRUE(len > 0, "track_expired escape: serialises");
    if (len <= 0) return;
    ASSERT_EQ_INT((int)strlen(line), len, "track_expired escape: length matches");
    ASSERT_TRUE(line[len - 1] == '\n', "track_expired escape: ends with newline");
    ASSERT_TRUE(strchr(line, '\n') == &line[len - 1], "track_expired escape: exactly one line");
    ASSERT_EQ_STR(line, "{\"event\":\"track_expired\",\"uas_id\":\"A\\\"\\\\\\u000aB\"}\n",
                  "track_expired escape: quote, backslash and newline escaped");
}

/* The fix for #7 must not change the event shape consumers already parse. */
static void test_track_expired_shape_unchanged(void){
    track_t t; memset(&t, 0, sizeof t);
    strcpy(t.uas_id, "DRONE123");
    t.verdict.finding_count = KX_MAX_FINDINGS;        /* findings must not affect the event */
    char line[640];                                   /* same size koraxd uses */
    int len = track_expired_to_json(&t, line, sizeof line);
    ASSERT_EQ_STR(line, "{\"event\":\"track_expired\",\"uas_id\":\"DRONE123\"}\n", "track_expired shape: unchanged");
    ASSERT_EQ_INT(len, (int)strlen(line), "track_expired shape: length");
    ASSERT_EQ_INT(track_expired_to_json(&t, line, 10), -2, "track_expired shape: small buffer reports -2");
    ASSERT_EQ_INT(track_expired_to_json(NULL, line, sizeof line), -1, "track_expired shape: NULL track rejected");
}

/* ---- Magpie P3 (integrity) + P4 (ID-format) rule tests ---- */

static void test_id_clone(void){
    track_table_t t; track_table_init(&t);
    int a = track_table_create(&t, 1000, "SAMEID");
    (void)track_table_create(&t, 1000, "SAMEID");   /* same UAS ID, second track */
    ASSERT_TRUE(magpie_validate_id_clone(&t.tracks[a], &t).rule & KX_RULE_DUPLICATION_DETECTED,
                "same UAS ID on two tracks is flagged as a clone");

    track_table_t s; track_table_init(&s);
    int c = track_table_create(&s, 1000, "UNIQUE");
    ASSERT_EQ_INT(magpie_validate_id_clone(&s.tracks[c], &s).rule, KX_RULE_NONE,
                  "single unique UAS ID is not flagged as a clone");
}

static void test_id_change_count(void){
    track_t t; memset(&t, 0, sizeof t);

    decoded_message_t m; memset(&m, 0, sizeof m);
    m.type = MESSAGETYPE_BASIC_ID;
    strcpy(m.data.basic_id.UASID, "FIRSTID");

    track_table_update(&t, 1000, &m);
    ASSERT_EQ_INT(t.id_change_count, 0, "first basic id with no change counted");

    track_table_update(&t, 1001, &m);   /* repeat of same id */
    ASSERT_EQ_INT(t.id_change_count, 0, "repeat of same id with no change counted");

    strcpy(m.data.basic_id.UASID, "SECONDID");
    track_table_update(&t, 1002, &m);
    ASSERT_EQ_INT(t.id_change_count, 1, "different id with change counted");
    ASSERT_EQ_STR(t.uas_id, "SECONDID", "uas_id updated to new value");

    track_table_update(&t, 1003, &m);   /* repeat of new id */
    ASSERT_EQ_INT(t.id_change_count, 1, "repeat of new id with no additional change");

    strcpy(m.data.basic_id.UASID, "THIRDID");
    track_table_update(&t, 1004, &m);
    ASSERT_EQ_INT(t.id_change_count, 2, "second distinct change counted");
}

static void test_id_churn(void){
    track_t t; memset(&t, 0, sizeof t);
    magpie_thresholds_t th = MAGPIE_DEFAULT_THRESHOLDS;   /* id_churn_limit = KX_ID_CHURN_LIMIT */

    t.id_change_count = 0;
    ASSERT_EQ_INT(magpie_validate_id_churn(&t, &th).rule, KX_RULE_NONE, "no id changes and not flagged");

    t.id_change_count = 1;
    ASSERT_EQ_INT(magpie_validate_id_churn(&t, &th).rule, KX_RULE_NONE, "one id change and is below limit, not flagged");

    t.id_change_count = 2;
    ASSERT_TRUE(magpie_validate_id_churn(&t, &th).rule & KX_RULE_ID_CHURN, "two id changes and is at limit, flagged");

    t.id_change_count = 5;
    ASSERT_TRUE(magpie_validate_id_churn(&t, &th).rule & KX_RULE_ID_CHURN, "many id changes and is still flagged");

    ASSERT_EQ_INT(magpie_validate_id_churn(NULL, &th).rule, KX_RULE_NONE, "null track and safe no-op");
    ASSERT_EQ_INT(magpie_validate_id_churn(&t, NULL).rule, KX_RULE_NONE, "null thresholds and safe no-op");
}

static void test_kinematic_teleport(void){
    magpie_thresholds_t th = MAGPIE_DEFAULT_THRESHOLDS;   /* teleport_threshold = KX_TELEPORT_THRESHOLD (5000 km/h) */

    /* positive: ~111 km in 1 s is far beyond even the teleport bar */
    track_t fast; memset(&fast, 0, sizeof fast);
    fast.has_location = 1; fast.msg_count_location = 2;
    fast.prev_location.Latitude = 51.0; fast.prev_location.Longitude = 0.0;
    fast.location.Latitude      = 52.0; fast.location.Longitude      = 0.0;
    fast.prev_location_seen = 1000; fast.last_location_seen = 1001;
    ASSERT_TRUE(magpie_validate_kinematic_teleport(NULL, &fast, &th).rule == KX_RULE_NONE,
                "null table argument is handled safely");
    track_table_t dummy_table; track_table_init(&dummy_table);
    ASSERT_TRUE(magpie_validate_kinematic_teleport(&dummy_table, &fast, &th).rule & KX_RULE_IMPLAUSIBLE_KINEMATIC_TELEPORT,
                "impossible speed -- flagged");

    /* negative: a small move over 10 s is nowhere near the teleport bar */
    track_t slow; memset(&slow, 0, sizeof slow);
    slow.has_location = 1; slow.msg_count_location = 2;
    slow.prev_location.Latitude = 51.0000; slow.location.Latitude = 51.0001;
    slow.prev_location_seen = 1000; slow.last_location_seen = 1010;
    ASSERT_EQ_INT(magpie_validate_kinematic_teleport(&dummy_table, &slow, &th).rule, KX_RULE_NONE,
                  "normal move -- not flagged");

    /* first fix on a track: prev_location is still zeroed at (0,0), which
       must not be compared against as if it were a real prior position. */
    track_t first; memset(&first, 0, sizeof first);
    first.has_location = 1; first.msg_count_location = 1;
    first.location.Latitude = 51.4778; first.location.Longitude = -0.0014;
    first.last_location_seen = 5000;
    ASSERT_EQ_INT(magpie_validate_kinematic_teleport(&dummy_table, &first, &th).rule, KX_RULE_NONE,
                  "first location fix is not flagged");

    ASSERT_EQ_INT(magpie_validate_kinematic_teleport(&dummy_table, NULL, &th).rule, KX_RULE_NONE,
                  "null track argument is handled safely");
    ASSERT_EQ_INT(magpie_validate_kinematic_teleport(&dummy_table, &fast, NULL).rule, KX_RULE_NONE,
                  "null thresholds -- safe no-op");
}

static void test_counter_replay(void){
    track_t t; memset(&t, 0, sizeof t);
    t.have_counter = true; t.last_msg_counter = 10;

    uint8_t repeat = 10, forward = 11, backward = 5, wrap = 1;
    ASSERT_TRUE(magpie_validate_counter_replay(&t, &repeat).rule & KX_RULE_COUNTER_REPLAY,
                "repeated counter is flagged as a replay");
    ASSERT_EQ_INT(magpie_validate_counter_replay(&t, &forward).rule, KX_RULE_NONE,
                  "forward counter is not flagged");
    ASSERT_TRUE(magpie_validate_counter_replay(&t, &backward).rule & KX_RULE_COUNTER_REPLAY,
                "backward counter is flagged as a replay");

    t.last_msg_counter = 255;   /* wrap: 255 -> 1 is a forward step of 2 */
    ASSERT_EQ_INT(magpie_validate_counter_replay(&t, &wrap).rule, KX_RULE_NONE,
                  "counter wrap from 255 to 1 is treated as forward progress");
}

static void test_rssi_position(void){
    magpie_thresholds_t th = MAGPIE_DEFAULT_THRESHOLDS;
    th.has_sensor_pos = true; th.sensor_lat = 53.0; th.sensor_lon = -8.0;
    track_table_t tbl; track_table_init(&tbl);

    /* spoof: claims ~55 km away but the signal is strong */
    track_t far; memset(&far, 0, sizeof far);
    far.has_location = 1; far.location.Latitude = 53.5; far.location.Longitude = -8.0;
    far.last_rssi_dbm = -45; far.has_rssi = true;
    ASSERT_TRUE(magpie_validate_rssi_position(&tbl, &far, &th).rule & KX_RULE_RSSI_POSITION,
                "distant position claim with a strong signal is flagged");

    /* consistent: ~100 m away with a weak signal */
    track_t near; memset(&near, 0, sizeof near);
    near.has_location = 1; near.location.Latitude = 53.0009; near.location.Longitude = -8.0;
    near.last_rssi_dbm = -95; near.has_rssi = true;
    ASSERT_EQ_INT(magpie_validate_rssi_position(&tbl, &near, &th).rule, KX_RULE_NONE,
                  "nearby position claim with a weak signal is not flagged");

    /* no sensor position configured -> rule disabled */
    magpie_thresholds_t off = th; off.has_sensor_pos = false;
    ASSERT_EQ_INT(magpie_validate_rssi_position(&tbl, &far, &off).rule, KX_RULE_NONE,
                  "absence of a configured sensor position is not judged");
}

static void test_uasid_format(void){
    droneID_basicID_data good; memset(&good, 0, sizeof good);
    good.IDType = DRONE_ID_IDTYPE_SERIAL_NUMBER;
    strcpy(good.UASID, "1871C000000007000");   /* standard example: mfr 1871, len C=12, 12-char body */
    ASSERT_EQ_INT(magpie_validate_uasid_format(&good).rule, KX_RULE_NONE,
                  "valid CTA-2063-A serial number is compliant");

    droneID_basicID_data shortbody = good;
    strcpy(shortbody.UASID, "1871C00007");      /* length code says 12, body is 5 */
    ASSERT_TRUE(magpie_validate_uasid_format(&shortbody).rule & KX_RULE_UASID_FORMAT,
                "mismatch between declared and actual length is flagged");

    droneID_basicID_data badchar = good;
    strcpy(badchar.UASID, "1871C00000000000I"); /* body contains 'I' (not allowed) */
    ASSERT_TRUE(magpie_validate_uasid_format(&badchar).rule & KX_RULE_UASID_FORMAT,
                "excluded character in the serial body is flagged");

    droneID_basicID_data caa_good; memset(&caa_good, 0, sizeof caa_good);
    caa_good.IDType = DRONE_ID_IDTYPE_CAA_REGISTRATION_ID;
    strcpy(caa_good.UASID, "GBR-CAA-123456");
    ASSERT_EQ_INT(magpie_validate_uasid_format(&caa_good).rule, KX_RULE_NONE,
                  "valid CAA registration id is compliant");

    droneID_basicID_data caa_bad = caa_good;
    strcpy(caa_bad.UASID, "GBR#CAA#123456");   /* '#' outside the alnum/-/. charset */
    ASSERT_TRUE(magpie_validate_uasid_format(&caa_bad).rule & KX_RULE_UASID_FORMAT,
                "CAA registration id with an invalid character is flagged");

    droneID_basicID_data uuid_good; memset(&uuid_good, 0, sizeof uuid_good);
    uuid_good.IDType = DRONE_ID_IDTYPE_UTM_ASSIGNED_UUID;
    uuid_good.UASID[6] = (char)0x40;   /* version nibble 4 */
    uuid_good.UASID[8] = (char)0x80;   /* variant bits 10 */
    ASSERT_EQ_INT(magpie_validate_uasid_format(&uuid_good).rule, KX_RULE_NONE,
                  "UUID with a valid version and variant is compliant");

    droneID_basicID_data uuid_bad_version = uuid_good;
    uuid_bad_version.UASID[6] = (char)0x00;   /* version 0 is not defined */
    ASSERT_TRUE(magpie_validate_uasid_format(&uuid_bad_version).rule & KX_RULE_UASID_FORMAT,
                "UUID with an invalid version nibble is flagged");

    droneID_basicID_data uuid_bad_variant = uuid_good;
    uuid_bad_variant.UASID[8] = (char)0x00;   /* variant bits must be 10, not 00 */
    ASSERT_TRUE(magpie_validate_uasid_format(&uuid_bad_variant).rule & KX_RULE_UASID_FORMAT,
                "UUID with invalid variant bits is flagged");

    droneID_basicID_data session_good; memset(&session_good, 0, sizeof session_good);
    session_good.IDType = DRONE_ID_IDTYPE_SPECIFIC_SESSION_ID;
    strcpy(session_good.UASID, "SESSION-0001A2B3");
    ASSERT_EQ_INT(magpie_validate_uasid_format(&session_good).rule, KX_RULE_NONE,
                  "session id with sane characters is compliant");

    droneID_basicID_data session_bad = session_good;
    strcpy(session_bad.UASID, "SESSION#0001");   /* '#' outside the permitted charset */
    ASSERT_TRUE(magpie_validate_uasid_format(&session_bad).rule & KX_RULE_UASID_FORMAT,
                "session id with a garbled character is flagged");
}

static void test_operator_id_format(void){
    OperatorID_data good; memset(&good, 0, sizeof good);
    strcpy(good.OperatorId, "IRL87astrdge12k8");   /* 3-letter country prefix + alphanumeric */
    ASSERT_EQ_INT(magpie_validate_operator_id_format(&good).rule, KX_RULE_NONE,
                  "valid operator id is compliant");

    OperatorID_data bad = good;
    strcpy(bad.OperatorId, "12387astrdge12k8");    /* prefix not letters */
    ASSERT_TRUE(magpie_validate_operator_id_format(&bad).rule & KX_RULE_OPERATOR_ID_FORMAT,
                "non-letter country prefix is flagged");
}

static void test_eu_class_consistency(void){
    sys_data open_ok; memset(&open_ok, 0, sizeof open_ok);
    open_ok.CategoryEU = CATEGORY_EU_OPEN; open_ok.ClassEU = CLASS_EU_CLASS_1;
    ASSERT_EQ_INT(magpie_validate_eu_class_consistency(&open_ok).rule, KX_RULE_NONE,
                  "open category with class 1 is consistent");

    sys_data open_bad; memset(&open_bad, 0, sizeof open_bad);
    open_bad.CategoryEU = CATEGORY_EU_OPEN; open_bad.ClassEU = CLASS_EU_CLASS_5;
    ASSERT_TRUE(magpie_validate_eu_class_consistency(&open_bad).rule & KX_RULE_EU_CLASS_CONSISTENCY,
                "open category with class 5 is inconsistent, since class 5 is specific-only");

    sys_data cert; memset(&cert, 0, sizeof cert);
    cert.CategoryEU = CATEGORY_EU_CERTIFIED; cert.ClassEU = CLASS_EU_CLASS_1;
    ASSERT_TRUE(magpie_validate_eu_class_consistency(&cert).rule & KX_RULE_EU_CLASS_CONSISTENCY,
                "certified category with a class marking is inconsistent");

    sys_data undecl; memset(&undecl, 0, sizeof undecl);   /* both undeclared */
    ASSERT_EQ_INT(magpie_validate_eu_class_consistency(&undecl).rule, KX_RULE_NONE,
                  "undeclared category and class are not judged");
}

static void test_config_resolve_path(void){
    char *no_flag[]   = { "koraxd", NULL };
    char *with_flag[] = { "koraxd", "--config", "/cli.conf", NULL };

    ASSERT_EQ_STR(config_resolve_path(1, no_flag, NULL), KX_DEFAULT_CONFIG_PATH,
                  "no env, no flag -> default");

    ASSERT_EQ_STR(config_resolve_path(1, no_flag, "/env.conf"), "/env.conf",
                  "env overrides default");

    ASSERT_EQ_STR(config_resolve_path(3, with_flag, "/env.conf"), "/cli.conf",
                  "--config overrides env");

    ASSERT_EQ_STR(config_resolve_path(1, no_flag, ""), KX_DEFAULT_CONFIG_PATH,
                  "empty env falls back to default");

    char *dangling[] = { "koraxd", "--config", NULL };
    ASSERT_EQ_STR(config_resolve_path(2, dangling, NULL), KX_DEFAULT_CONFIG_PATH,
                  "--confiJg without a value is ignored");
}

static void test_config_export_max_mb(void){
    korax_config_t cfg;
    config_defaults(&cfg);
    ASSERT_EQ_INT(cfg.export_max_mb, KX_DEFAULT_EXPORT_MAX_MB, "default export_max_mb");

    const char *path = "/tmp/korax_test_export.conf";
    FILE *f = fopen(path, "w");
    ASSERT_TRUE(f != NULL, "temp config opens for write");
    if (f == NULL) return;
    fputs("[output]\nexport_max_mb = 5\n", f);
    fclose(f);
    ASSERT_EQ_INT(config_load_file(&cfg, path), 0, "file: export_max_mb loads");
    ASSERT_EQ_INT(cfg.export_max_mb, 5, "file sets export_max_mb");

    ASSERT_EQ_INT(run_cli(&cfg, "--export-max-mb", "7"), 0, "CLI export-max-mb parses");
    ASSERT_EQ_INT(cfg.export_max_mb, 7, "CLI overrides file");
    ASSERT_TRUE(run_cli(&cfg, "--export-max-mb", "abc") != 0, "non-numeric export-max-mb rejected");

    f = fopen(path, "w");
    if (f != NULL) { fputs("[output]\nexport_max_mb = lots\n", f); fclose(f); }
    ASSERT_TRUE(config_load_file(&cfg, path) != 0, "file: non-numeric export_max_mb rejected");
    remove(path);
}

int main(void){
    printf("Running Raven decoder tests (real ODID fixtures)...\n\n");
    test_string_helpers();
    test_basic_id();
    test_location();
    test_auth();
    test_self_id();
    test_system();
    test_operator_id();
    test_error_paths();
    test_message_pack_valid();
    test_message_pack_errors();
    test_jump_distance();
    test_magpie_reserved_bits();
    test_magpie_counter_replay();
    test_output_json();
    test_server_feed();
    test_config();
    test_config_validate();
    test_config_cli();
    test_config_file_sensor_equator();
    test_logging();
    test_pack_multi_drone();
    test_expiry();
    test_find_by_mac();
    test_ble_extraction();
    test_create_by_mac();
    test_mac_multi_drone();
    test_ble_frame_plumbing();
    test_ble_counter_replay_end_to_end();
    test_pipeline_stores_verdict();
    test_track_expired_escapes_uas_id();
    test_track_expired_shape_unchanged();
    test_previous_location_tracking();
    test_first_location_has_no_previous();
    test_previous_location_rolls_forward();
    test_magpie_required_missing();
    test_magpie_grace_window();
    test_magpie_location_range();
    test_magpie_basic_id();
    test_magpie_jump();
    test_magpie_validate_composed();
    test_magpie_config_thresholds();
    test_golden_verdict();
    test_id_clone();
    test_id_change_count();
    test_id_churn();
    test_kinematic_teleport();
    test_counter_replay();
    test_rssi_position();
    test_uasid_format();
    test_operator_id_format();
    test_eu_class_consistency();
    test_config_resolve_path();
    test_config_export_max_mb();
    printf("\nTests run   : %d\n", tests_run);
    printf("Tests failed: %d\n", tests_failed);
    if (tests_failed == 0) { printf("\nALL TESTS PASSED\n"); return 0; }
    printf("\nSOME TESTS FAILED\n");
    return 1;
}
