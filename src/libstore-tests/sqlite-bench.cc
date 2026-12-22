#include "nix/store/sqlite.hh"
#include "nix/util/file-system.hh"

#include <benchmark/benchmark.h>
#include <cassert>

namespace nix {

static void BM_SQLitePointLookup(benchmark::State & state)
{
    auto tmpDir = createTempDir();
    AutoDelete delTmpDir(tmpDir);

    SQLite db(tmpDir / "bench.sqlite", {.useWAL = true});
    db.isCache();
    db.exec(R"sql(
        create table Items (
            parent integer not null,
            name text,
            type integer not null,
            value text,
            primary key (parent, name)
        );
    )sql");

    constexpr int64_t numRows = 1024;
    {
        SQLiteTxn txn(db);
        SQLiteStmt insert(db, "insert into Items(parent, name, type, value) values (?, ?, ?, ?)");
        for (int64_t i = 0; i < numRows; ++i)
            insert.use().apply(i).apply("type").apply(2).apply("derivation").exec();
        txn.commit();
    }

    SQLiteTxn readTxn(db);
    SQLiteStmt query(db, "select rowid, type, value from Items where parent = ? and name = ?");

    int64_t i = 0;
    for (auto _ : state) {
        auto q = query.use();
        q.apply(i).apply("type");
        bool hasRow = q.next();
        assert(hasRow);
        benchmark::DoNotOptimize(hasRow);
        benchmark::DoNotOptimize(q.getInt(0));
        benchmark::DoNotOptimize(q.getInt(1));
        benchmark::DoNotOptimize(q.getStr(2));
        if (++i == numRows)
            i = 0;
    }

    state.SetItemsProcessed(state.iterations());
}

BENCHMARK(BM_SQLitePointLookup);

} // namespace nix
