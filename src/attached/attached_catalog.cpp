#include "dbconnector/attached/attached_catalog.hpp"

#include "duckdb/catalog/catalog.hpp"

namespace dbconnector {
namespace attached {

using namespace duckdb;

AttachedCatalog::AttachedCatalog(shared_ptr<AttachedDatabase> database_p, Catalog &catalog_p)
    : database(std::move(database_p)), catalog(&catalog_p) {
}

AttachedCatalog::operator bool() const noexcept {
	return catalog != nullptr;
}

bool AttachedCatalog::operator!() const noexcept {
	return !static_cast<bool>(*this);
}

AttachedCatalog AttachedCatalog::Lookup(ClientContext &ctx, const std::string &catalog_type, const Identifier &name) {
	// the database that the transaction uses under the name, which it keeps after a detach
	optional_ptr<AttachedDatabase> db = DatabaseManager::Get(ctx).GetDatabase(ctx, name);
	if (!db) {
		return AttachedCatalog();
	}
	Catalog &catalog = db->GetCatalog();
	if (catalog.GetCatalogType() != catalog_type) {
		return AttachedCatalog();
	}
	return AttachedCatalog(db->shared_from_this(), catalog);
}

} // namespace attached
} // namespace dbconnector
