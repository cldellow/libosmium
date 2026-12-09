#include "catch.hpp"

#include <osmium/builder/attr.hpp>
#include <osmium/io/header.hpp>
#include <osmium/io/opl_input.hpp>
#include <osmium/io/opl_output.hpp>
#include <osmium/io/pbf_input.hpp>
#include <osmium/io/pbf_output.hpp>
#include <osmium/io/reader.hpp>
#include <osmium/io/untagged_nodes_filter.hpp>
#include <osmium/io/writer.hpp>
#include <osmium/memory/buffer.hpp>
#include <osmium/osm/node.hpp>

#include <atomic>
#include <string>
#include <vector>

// With an untagged_nodes_filter, the PBF reader leaves out nodes without
// tags for which the filter returns false, without building them. Every
// node it does return must be exactly as written: skipping a node must not
// throw off the delta-coded fields of the nodes after it.

namespace {

constexpr int count = 20000; // nodes: 3 blocks at 8000 per block

bool tagged(int id) {
    return id % 7 == 0;
}

void write_file(const std::string& filename, bool metadata) {
    osmium::memory::Buffer buffer{1024UL * 1024UL, osmium::memory::Buffer::auto_grow::yes};
    using namespace osmium::builder::attr; // NOLINT(google-build-using-namespace)
    for (int id = 1; id <= count; ++id) {
        const std::string user = "user" + std::to_string(id % 13);
        if (tagged(id)) {
            osmium::builder::add_node(buffer, _id(id), _version(id % 5 + 1), _cid(1000 + id), _uid(id % 13 + 1),
                                      _user(user), _timestamp(osmium::Timestamp{1000000 + id}),
                                      _location(id * 0.0001, id * 0.00005), _tag("name", "n" + std::to_string(id)));
        } else {
            osmium::builder::add_node(buffer, _id(id), _version(id % 5 + 1), _cid(1000 + id), _uid(id % 13 + 1),
                                      _user(user), _timestamp(osmium::Timestamp{1000000 + id}),
                                      _location(id * 0.0001, id * 0.00005));
        }
    }
    osmium::io::Header header;
    osmium::io::File file{filename};
    if (!metadata) {
        file.set("add_metadata", "false");
    }
    osmium::io::Writer writer{file, header, osmium::io::overwrite::allow};
    writer(std::move(buffer));
    writer.close();
}

void check_node(const osmium::Node& node, bool metadata) {
    const auto id = static_cast<int>(node.id());
    REQUIRE(node.location() == osmium::Location{id * 0.0001, id * 0.00005});
    if (metadata) {
        REQUIRE(node.version() == static_cast<osmium::object_version_type>(id % 5 + 1));
        REQUIRE(node.changeset() == static_cast<osmium::changeset_id_type>(1000 + id));
        REQUIRE(node.uid() == static_cast<osmium::user_id_type>(id % 13 + 1));
        REQUIRE(std::string{node.user()} == "user" + std::to_string(id % 13));
        REQUIRE(node.timestamp() == osmium::Timestamp{1000000 + id});
    }
    if (tagged(id)) {
        REQUIRE(node.tags().size() == 1);
        REQUIRE(std::string{node.tags()["name"]} == "n" + std::to_string(id));
    } else {
        REQUIRE(node.tags().empty());
    }
}

// Read the file, keeping untagged nodes with an even id; return the ids.
std::vector<int> read_ids(const std::string& filename, bool metadata, std::atomic<int>& calls) {
    osmium::io::Reader reader{filename, osmium::io::untagged_nodes_filter{[&calls](osmium::object_id_type id) {
        ++calls;
        return id % 2 == 0;
    }}};
    std::vector<int> ids;
    while (const osmium::memory::Buffer buffer = reader.read()) {
        for (const auto& node : buffer.select<osmium::Node>()) {
            check_node(node, metadata);
            ids.push_back(static_cast<int>(node.id()));
        }
    }
    reader.close();
    return ids;
}

std::vector<int> expected_ids() {
    std::vector<int> ids;
    for (int id = 1; id <= count; ++id) {
        if (tagged(id) || id % 2 == 0) {
            ids.push_back(id);
        }
    }
    return ids;
}

int untagged_count() {
    int n = 0;
    for (int id = 1; id <= count; ++id) {
        if (!tagged(id)) {
            ++n;
        }
    }
    return n;
}

} // anonymous namespace

TEST_CASE("Untagged nodes filter: PBF with metadata") {
    const std::string filename{"test-pbf-untagged-meta.osm.pbf"};
    write_file(filename, true);
    std::atomic<int> calls{0};
    REQUIRE(read_ids(filename, true, calls) == expected_ids());
    REQUIRE(calls == untagged_count());
}

TEST_CASE("Untagged nodes filter: PBF without metadata") {
    const std::string filename{"test-pbf-untagged-nometa.osm.pbf"};
    write_file(filename, false);
    std::atomic<int> calls{0};
    REQUIRE(read_ids(filename, false, calls) == expected_ids());
    REQUIRE(calls == untagged_count());
}

TEST_CASE("Untagged nodes filter: other formats read every node") {
    const std::string filename{"test-pbf-untagged.opl"};
    write_file(filename, true);
    std::atomic<int> calls{0};
    REQUIRE(read_ids(filename, true, calls).size() == count);
    REQUIRE(calls == 0);
}

TEST_CASE("Untagged nodes filter: no filter reads every node") {
    const std::string filename{"test-pbf-untagged-none.osm.pbf"};
    write_file(filename, true);
    osmium::io::Reader reader{filename};
    int n = 0;
    while (const osmium::memory::Buffer buffer = reader.read()) {
        for (const auto& node : buffer.select<osmium::Node>()) {
            check_node(node, true);
            ++n;
        }
    }
    reader.close();
    REQUIRE(n == count);
}
