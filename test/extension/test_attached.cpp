#include "test_common.hpp"

#include "duckdb/main/client_context.hpp"
#include "duckdb/main/connection.hpp"
#include "duckdb/main/database.hpp"

#include "dbconnector/attached/attached_catalog.hpp"

static const std::string group_name = "[attached]";

using dbconnector::attached::AttachedCatalog;

static duckdb::unique_ptr<duckdb::QueryResult> Run(duckdb::Connection &con, const std::string &query) {
	auto result = con.Query(query);
	if (result->HasError()) {
		FAIL(result->GetError());
	}
	return result;
}

static int64_t ReadValue(duckdb::Connection &con) {
	auto result = Run(con, "SELECT i FROM s.t");
	for (auto &row : *result) {
		return row.GetValue<int64_t>(0);
	}
	FAIL("no row");
	return 0;
}

static duckdb::Catalog *LookupCatalog(duckdb::Connection &con, const std::string &catalog_type,
                                      const std::string &name) {
	duckdb::Catalog *result = nullptr;
	con.context->RunFunctionInTransaction([&]() {
		auto attached = AttachedCatalog::Lookup(*con.context, catalog_type, duckdb::Identifier(name));
		if (attached) {
			result = &attached.Get<duckdb::Catalog>();
		}
	});
	return result;
}

TEST_CASE("Test attached catalog lookup of a detached database in an open transaction", group_name) {
	duckdb::DuckDB db(nullptr);
	duckdb::Connection con(db);
	duckdb::Connection reader(db);

	Run(con, "ATTACH ':memory:' AS s");
	Run(con, "CREATE TABLE s.t AS SELECT 1 AS i");

	Run(reader, "BEGIN");
	REQUIRE(ReadValue(reader) == 1);
	auto first = LookupCatalog(reader, "duckdb", "s");
	REQUIRE(first != nullptr);

	// another database takes the name while the transaction is open
	Run(con, "DETACH s");
	Run(con, "ATTACH ':memory:' AS s");
	Run(con, "CREATE TABLE s.t AS SELECT 2 AS i");

	// the transaction keeps the database it read
	REQUIRE(LookupCatalog(reader, "duckdb", "s") == first);
	REQUIRE(ReadValue(reader) == 1);
	Run(reader, "COMMIT");

	// a new transaction finds the database that has the name now
	auto second = LookupCatalog(reader, "duckdb", "s");
	REQUIRE(second != nullptr);
	REQUIRE(second != first);
	REQUIRE(ReadValue(reader) == 2);

	REQUIRE(LookupCatalog(reader, "sqlite", "s") == nullptr);
	REQUIRE(LookupCatalog(reader, "duckdb", "missing") == nullptr);
}
