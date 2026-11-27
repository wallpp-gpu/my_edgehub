#include <stdio.h>
#include <sqlite3.h>

#include <database.h>

static sqlite3 *g_db = NULL;        //代表打开一个数据库连接

static int execute_sql(const char *sql)  //建表辅助函数
{
    char *error_message = NULL;

    int rc = sqlite3_exec(g_db, sql, NULL, NULL, &error_message);

    if(rc != SQLITE_OK){
        fprintf(stderr, "SQL error: %s\n", error_message);
        sqlite3_free(error_message);

        return -1;
    }
    return 0;
}

int database_init(const char *db_path)
{
    if(sqlite3_open(db_path, &g_db) != SQLITE_OK){       //如果不存在就会自动创建
        fprintf(stderr, "sqlite open failed: %s\n", sqlite3_errmsg(g_db));
        return -1;
    }

    const char *events_sql =
        "CREATE TABLE IF NOT EXISTS events ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "type INTEGER NOT NULL,"
        "level INTEGER NOT NULL,"
        "timestamp INTEGER NOT NULL,"
        "source TEXT,"
        "payload TEXT"
        ");";

    const char *devices_sql =
        "CREATE TABLE IF NOT EXISTS devices ("
        "id INTEGER PRIMARY KEY,"
        "status TEXT NOT NULL,"
        "speed INTEGER NOT NULL,"
        "updated_at INTEGER NOT NULL"
        ");";

    const char *alerts_sql =
        "CREATE TABLE IF NOT EXISTS alerts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "type INTEGER NOT NULL,"
        "level INTEGER NOT NULL,"
        "timestamp INTEGER NOT NULL,"
        "source TEXT,"
        "message TEXT"
        ");";

    if(execute_sql(events_sql) < 0) return -1;
    if(execute_sql(devices_sql) < 0) return -1;
    if(execute_sql(alerts_sql) < 0) return -1;

    return 0;
}

int database_insert_event(const Event *event)
{
    const char *sql = 
        "INSERT INTO events "
        "(type, level, timestamp, source, payload) "
        "VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt *stmt;

    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK){
        return -1;
    }   //sql模板

    sqlite3_bind_int(stmt, 1, event->type);
    sqlite3_bind_int(stmt, 2, event->level);
    sqlite3_bind_int64(stmt, 3, event->timestamp);
    sqlite3_bind_text(stmt, 4, event->source, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, event->payload, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);  //绑定参数

    sqlite3_finalize(stmt);

    if(rc != SQLITE_DONE){
        return -1;
    }

    return 0;
}

void database_event_handler(const Event *event)
{
    database_insert_event(event);
}

int database_update_device(int device_id, const char *status, int speed)  //设备表更新
{
    const char *sql = 
        "INSERT INTO devices "
        "(id, status, speed, updated_at) "
        "VALUES (?, ?, ?, strftime('%s','now')) "
        "ON CONFLICT(id) DO UPDATE SET "
        "status=excluded.status,"
        "speed=excluded.speed,"
        "updated_at=excluded.updated_at;";

    sqlite3_stmt *stmt;

    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK){
        return -1;
    }

    sqlite3_bind_int(stmt, 1, device_id);

    sqlite3_bind_text(stmt, 2, status, -1, SQLITE_TRANSIENT);

    sqlite3_bind_int(stmt, 3, speed);

    int rc = sqlite3_step(stmt);

    sqlite3_finalize(stmt);

    return
        rc == SQLITE_DONE
        ? 0
        : -1;
}

void database_close(void)
{
    if(g_db != NULL){
        sqlite3_close(g_db);
        g_db = NULL;
    }
}