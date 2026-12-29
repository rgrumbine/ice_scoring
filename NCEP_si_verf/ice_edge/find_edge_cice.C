// Standalone NetCDF edge finder. Model layout matches concentration/generic.C.
#include <netcdf.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using Grid = std::vector<double>;

void check(int status) {
    if (status != NC_NOERR) throw std::runtime_error(nc_strerror(status));
}

Grid read_grid(int file, const std::string &name, size_t nx, size_t ny) {
    int id, rank, dims[NC_MAX_VAR_DIMS];
    check(nc_inq_varid(file, name.c_str(), &id));
    check(nc_inq_var(file, id, nullptr, nullptr, &rank, dims, nullptr));
    if (rank < 2) throw std::runtime_error("Expected a grid: " + name);
    for (int d = 0; d < rank; ++d) {
        size_t n;
        check(nc_inq_dimlen(file, dims[d], &n));
        if (n != (d == rank-1 ? nx : d == rank-2 ? ny : 1))
            throw std::runtime_error("Grid shape mismatch: " + name);
    }
    Grid values(nx * ny);
    check(nc_get_var_double(file, id, values.data()));
    for (auto attr : {"_FillValue", "missing_value"}) {
        size_t count;
        if (nc_inq_attlen(file, id, attr, &count) == NC_ENOTATT) continue;
        check(nc_inq_attlen(file, id, attr, &count));
        Grid missing(count);
        check(nc_get_att_double(file, id, attr, missing.data()));
        for (double marker : missing)
            for (double &v : values) if (v == marker) v = NAN;
    }
    return values;
}

int main(int argc, char **argv) try {
    if (argc != 5) throw std::runtime_error(
        "Usage: find_edge_cice skip_hr forecast.nc threshold model.def");
    std::ifstream skip(argv[1], std::ios::binary), def(argv[4]);
    if (!skip) throw std::runtime_error("Cannot open skip file");
    size_t nx, ny;
    std::string lat, lon, area, conc, thick;
    if (!(def >> nx >> ny >> lat >> lon >> area >> conc >> thick) ||
        !nx || !ny || nx > Grid().max_size() / ny)
        throw std::runtime_error("Invalid model definition");
    size_t used;
    double level = std::stod(argv[3], &used);
    if (used != std::string(argv[3]).size() || !std::isfinite(level))
        throw std::runtime_error("Invalid threshold");
    int file;
    check(nc_open(argv[2], NC_NOWRITE, &file));
    auto y = read_grid(file, lat, nx, ny);
    auto x = read_grid(file, lon, nx, ny);
    auto ice = read_grid(file, conc, nx, ny);
    check(nc_close(file));

    auto edge = [&](size_t a, size_t b) {
        if (!(ice[b] < level) || !std::isfinite(ice[b])) return;
        double longitude = x[a] + std::remainder(x[b] - x[a], 360.) / 2;
        double latitude = (y[a] + y[b]) / 2;
        if (std::isfinite(longitude) && std::isfinite(latitude))
            std::printf("%f %f\n", std::remainder(longitude, 360.), latitude);
    };
    for (size_t i = 0; i < ice.size(); ++i) {
        if (!(ice[i] >= level) || !std::isfinite(ice[i])) continue;
        if (i % nx) edge(i, i-1);
        if (i % nx + 1 < nx) edge(i, i+1);
        if (i >= nx) edge(i, i-nx);
        if (i + nx < ice.size()) edge(i, i+nx);
    }
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
