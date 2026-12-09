#include "catch.hpp"

#include <osmium/builder/attr.hpp>
#include <osmium/io/header.hpp>
#include <osmium/io/pbf_input.hpp>
#include <osmium/io/pbf_output.hpp>
#include <osmium/io/reader.hpp>
#include <osmium/io/writer.hpp>
#include <osmium/memory/buffer.hpp>
#include <osmium/osm/entity_bits.hpp>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// A sorted PBF file has all nodes, then all ways, then all relations. When
// a reader only wants ways or relations, the PBF parser seeks past the data
// blocks it doesn't need instead of decompressing them. These tests break
// the blocks that should be skipped, so reading fails unless they really are.

namespace {

constexpr int count = 20000; // of each type: 3 blocks each at 8000 per block

void write_file(const std::string& filename, bool sorted) {
    osmium::memory::Buffer buffer{1024UL * 1024UL, osmium::memory::Buffer::auto_grow::yes};
    using namespace osmium::builder::attr; // NOLINT(google-build-using-namespace)
    for (int i = 1; i <= count; ++i) {
        osmium::builder::add_node(buffer, _id(i), _version(1), _location(i * 0.0001, 1.0));
    }
    for (int i = 1; i <= count; ++i) {
        osmium::builder::add_way(buffer, _id(i), _version(1), _nodes({i, i + 1 > count ? 1 : i + 1}));
    }
    for (int i = 1; i <= count; ++i) {
        osmium::builder::add_relation(buffer, _id(i), _version(1), _member(osmium::item_type::way, i, "outer"));
    }

    osmium::io::Header header;
    if (sorted) {
        header.set("sorting", "Type_then_ID");
    }
    osmium::io::Writer writer{filename, header, osmium::io::overwrite::allow};
    writer(std::move(buffer));
    writer.close();
}

std::string read_bytes(const std::string& filename) {
    std::ifstream in{filename, std::ios::binary};
    return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

void write_bytes(const std::string& filename, const std::string& data) {
    std::ofstream out{filename, std::ios::binary | std::ios::trunc};
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

// Offsets of the data blobs (the "\x0a\x07OSMData" markers) in the file.
std::vector<std::size_t> data_blobs(const std::string& data) {
    const std::string marker{"\x0a\x07OSMData"};
    std::vector<std::size_t> result;
    for (auto pos = data.find(marker); pos != std::string::npos; pos = data.find(marker, pos + 1)) {
        result.push_back(pos);
    }
    return result;
}

// Overwrite the middle of a blob's compressed data, keeping its length.
void break_blob(std::string& data, std::size_t start, std::size_t end) {
    const auto size = (end - start) / 4;
    const auto pos = start + (end - start) / 2 - size / 2;
    for (std::size_t i = 0; i < size; ++i) {
        data[pos + i] = '\xff';
    }
}

std::size_t count_objects(const std::string& filename, osmium::osm_entity_bits::type types) {
    osmium::io::Reader reader{filename, types};
    std::size_t n = 0;
    while (const osmium::memory::Buffer buffer = reader.read()) {
        n += static_cast<std::size_t>(std::distance(buffer.select<osmium::OSMObject>().cbegin(), buffer.select<osmium::OSMObject>().cend()));
    }
    reader.close();
    return n;
}

// Blobs 0-2 hold nodes, 3-5 ways, 6-8 relations. A damaged block right
// next to the wanted ones is read (and reported) rather than skipped, since
// the reader can't tell what it held, so the tests damage blocks further in.
std::string make_file(const std::string& filename, bool sorted, const std::vector<int>& broken) {
    write_file(filename, sorted);
    auto data = read_bytes(filename);
    const auto blobs = data_blobs(data);
    REQUIRE(blobs.size() == 9);
    for (const auto b : broken) {
        break_blob(data, blobs[b], b + 1 < 9 ? blobs[b + 1] : data.size());
    }
    write_bytes(filename, data);
    return filename;
}

} // anonymous namespace

TEST_CASE("PBF skip: sorted file reads the same with and without skipping") {
    const auto filename = make_file("test-pbf-skip-intact.osm.pbf", true, {});
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::node) == count);
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::way) == count);
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::relation) == count);
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::way | osmium::osm_entity_bits::relation) == 2 * count);
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::node | osmium::osm_entity_bits::way) == 2 * count);
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::nwr) == 3 * count);
}

TEST_CASE("PBF skip: reading relations skips node and way blocks") {
    const auto filename = make_file("test-pbf-skip-relations.osm.pbf", true, {1, 4});
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::relation) == count);
}

TEST_CASE("PBF skip: reading ways skips node blocks and stops before relations") {
    const auto filename = make_file("test-pbf-skip-ways.osm.pbf", true, {1, 7});
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::way) == count);
}

TEST_CASE("PBF skip: reading nodes stops before ways") {
    const auto filename = make_file("test-pbf-skip-nodes.osm.pbf", true, {4, 7});
    REQUIRE(count_objects(filename, osmium::osm_entity_bits::node) == count);
}

TEST_CASE("PBF skip: damaged block next to the wanted ones is reported") {
    const auto filename = make_file("test-pbf-skip-edge.osm.pbf", true, {5});
    REQUIRE_THROWS(count_objects(filename, osmium::osm_entity_bits::relation));
}

TEST_CASE("PBF skip: damaged block just before the stop is reported") {
    const auto filename = make_file("test-pbf-skip-edge2.osm.pbf", true, {5});
    REQUIRE_THROWS(count_objects(filename, osmium::osm_entity_bits::way));
}

TEST_CASE("PBF skip: unsorted file is read in full") {
    const auto filename = make_file("test-pbf-skip-unsorted.osm.pbf", false, {1});
    REQUIRE_THROWS(count_objects(filename, osmium::osm_entity_bits::relation));
}

TEST_CASE("PBF skip: OSMIUM_PBF_SKIP_BLOBS=no reads in full") {
    const auto filename = make_file("test-pbf-skip-off.osm.pbf", true, {1});
    setenv("OSMIUM_PBF_SKIP_BLOBS", "no", 1);
    REQUIRE_THROWS(count_objects(filename, osmium::osm_entity_bits::relation));
    unsetenv("OSMIUM_PBF_SKIP_BLOBS");
}
