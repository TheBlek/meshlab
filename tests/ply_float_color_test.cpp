// Loads ASCII PLY files whose colors are stored as float or uchar RGBA and
// checks that ImporterPLY quantizes float channels into Color4b on both
// vertices and faces.

#include <vcg/complex/complex.h>
#include <wrap/io_trimesh/import_ply.h>

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

class PlyFace;
class PlyVertex;

struct PlyUsedTypes : public vcg::UsedTypes<
	vcg::Use<PlyVertex>::AsVertexType,
	vcg::Use<PlyFace>::AsFaceType> {};

class PlyVertex : public vcg::Vertex<PlyUsedTypes,
	vcg::vertex::Coord3f,
	vcg::vertex::Color4b,
	vcg::vertex::BitFlags> {};

// Face color is optional, matching CMeshO's vcg::face::Color4bOcf.
class PlyFace : public vcg::Face<PlyUsedTypes,
	vcg::face::InfoOcf,
	vcg::face::VertexRef,
	vcg::face::Color4bOcf,
	vcg::face::BitFlags> {};

class PlyMesh : public vcg::tri::TriMesh<
	std::vector<PlyVertex>,
	vcg::face::vector_ocf<PlyFace>> {};

namespace {

int g_failures = 0;

void fail(const std::string& msg)
{
	std::cerr << msg << "\n";
	++g_failures;
}

bool sameColor(const vcg::Color4b& c, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	return c[0] == r && c[1] == g && c[2] == b && c[3] == a;
}

void expectColor(const std::string& where, const vcg::Color4b& c,
                 unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	if (!sameColor(c, r, g, b, a)) {
		fail(where + " got (" + std::to_string(int(c[0])) + "," + std::to_string(int(c[1])) + "," +
		     std::to_string(int(c[2])) + "," + std::to_string(int(c[3])) + ") expected (" +
		     std::to_string(int(r)) + "," + std::to_string(int(g)) + "," +
		     std::to_string(int(b)) + "," + std::to_string(int(a)) + ")");
	}
}

std::string writePly(const std::string& name, const std::string& body)
{
	const std::string path = std::string("/tmp/") + name + ".ply";
	std::ofstream out(path.c_str());
	if (!out) {
		fail("could not write " + path);
		return std::string();
	}
	out << body;
	return path;
}

// MeshLab's open path calls LoadMask, enables whatever it reports, then Open.
bool loadPly(const std::string& path, PlyMesh& m, int& loadedMask)
{
	int mask = 0;
	if (!vcg::tri::io::ImporterPLY<PlyMesh>::LoadMask(path.c_str(), mask)) {
		fail("LoadMask failed for " + path);
		return false;
	}
	if (mask & vcg::tri::io::Mask::IOM_FACECOLOR)
		m.face.EnableColor();
	const int err = vcg::tri::io::ImporterPLY<PlyMesh>::Open(m, path.c_str(), loadedMask);
	if (err != 0) {
		fail("Open failed for " + path + " status " + std::to_string(err));
		return false;
	}
	const int colorBits = vcg::tri::io::Mask::IOM_VERTCOLOR | vcg::tri::io::Mask::IOM_FACECOLOR;
	if ((loadedMask & colorBits) != (mask & colorBits)) {
		fail("Open color mask " + std::to_string(loadedMask & colorBits) +
		     " != LoadMask " + std::to_string(mask & colorBits) + " for " + path);
		return false;
	}
	return true;
}

void expectMask(const std::string& where, int mask, bool vertex, bool face)
{
	const bool hasV = (mask & vcg::tri::io::Mask::IOM_VERTCOLOR) != 0;
	const bool hasF = (mask & vcg::tri::io::Mask::IOM_FACECOLOR) != 0;
	if (hasV != vertex)
		fail(where + (vertex ? " missing IOM_VERTCOLOR" : " unexpected IOM_VERTCOLOR"));
	if (hasF != face)
		fail(where + (face ? " missing IOM_FACECOLOR" : " unexpected IOM_FACECOLOR"));
}

const char* kTriangle =
	"element vertex 3\n"
	"property float x\n"
	"property float y\n"
	"property float z\n";

const char* kFaceIndex =
	"element face 1\n"
	"property list uchar int vertex_indices\n";

const char* kPositions =
	"0 0 0\n"
	"1 0 0\n"
	"0 1 0\n"
	"3 0 1 2";

void testBothFloat()
{
	// 0.5 rounds half up to 128. Values outside [0,1] clamp.
	// v0 (0, 128, 255, 0), v1 (255, 0, 128, 255), v2 (128, 128, 128, 128)
	// face (128, 0, 255, 0) — different from every vertex, so both were stored.
	const std::string path = writePly("ply_float_rgba_both",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property float red\nproperty float green\nproperty float blue\nproperty float alpha\n" +
		kFaceIndex +
		"property float red\nproperty float green\nproperty float blue\nproperty float alpha\n"
		"end_header\n"
		"0 0 0  0 0.5 1 -0.2\n"
		"1 0 0  1.2 0 0.5 1\n"
		"0 1 0  0.5 0.5 0.5 0.5\n"
		"3 0 1 2  0.5 -1 1.4 0\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("both float", mask, true, true);
	if (m.vn != 3 || m.fn != 1) {
		fail("both float: unexpected element counts");
		return;
	}
	expectColor("both float v0", m.vert[0].C(), 0, 128, 255, 0);
	expectColor("both float v1", m.vert[1].C(), 255, 0, 128, 255);
	expectColor("both float v2", m.vert[2].C(), 128, 128, 128, 128);
	expectColor("both float face", m.face[0].C(), 128, 0, 255, 0);
}

void testVertexFloatOnly()
{
	// No alpha property: missing float alpha stays opaque (255).
	const std::string path = writePly("ply_float_rgba_vert",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property float red\nproperty float green\nproperty float blue\n" +
		kFaceIndex +
		"end_header\n"
		"0 0 0  0.5 0 1\n"
		"1 0 0  0 0.5 0\n"
		"0 1 0  1 0 0.5\n"
		"3 0 1 2\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("vertex float only", mask, true, false);
	if (m.face.IsColorEnabled())
		fail("vertex float only: face color was enabled");
	expectColor("vertex float only v0", m.vert[0].C(), 128, 0, 255, 255);
	expectColor("vertex float only v1", m.vert[1].C(), 0, 128, 0, 255);
	expectColor("vertex float only v2", m.vert[2].C(), 255, 0, 128, 255);
}

void testFaceFloatOnly()
{
	const std::string path = writePly("ply_float_rgba_face",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		kFaceIndex +
		"property float red\nproperty float green\nproperty float blue\n"
		"end_header\n" +
		kPositions + "  0.5 1 0\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("face float only", mask, false, true);
	expectColor("face float only", m.face[0].C(), 128, 255, 0, 255);
}

void testUcharBoth()
{
	const std::string path = writePly("ply_uchar_rgba_both",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar alpha\n" +
		kFaceIndex +
		"property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar alpha\n"
		"end_header\n"
		"0 0 0  10 20 30 40\n"
		"1 0 0  11 21 31 41\n"
		"0 1 0  12 22 32 42\n"
		"3 0 1 2  50 60 70 80\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("uchar both", mask, true, true);
	expectColor("uchar v0", m.vert[0].C(), 10, 20, 30, 40);
	expectColor("uchar v1", m.vert[1].C(), 11, 21, 31, 41);
	expectColor("uchar v2", m.vert[2].C(), 12, 22, 32, 42);
	expectColor("uchar face", m.face[0].C(), 50, 60, 70, 80);
}

void testMixedUcharVertexFloatFace()
{
	const std::string path = writePly("ply_mixed_uchar_vert",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar alpha\n" +
		kFaceIndex +
		"property float red\nproperty float green\nproperty float blue\nproperty float alpha\n"
		"end_header\n"
		"0 0 0  9 8 7 6\n"
		"1 0 0  1 2 3 4\n"
		"0 1 0  5 6 7 8\n"
		"3 0 1 2  0.5 0.5 0 1\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("uchar vertex float face", mask, true, true);
	expectColor("mixed uchar v0", m.vert[0].C(), 9, 8, 7, 6);
	expectColor("mixed float face", m.face[0].C(), 128, 128, 0, 255);
}

void testMixedFloatVertexUcharFace()
{
	const std::string path = writePly("ply_mixed_float_vert",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property float red\nproperty float green\nproperty float blue\n" +
		kFaceIndex +
		"property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar alpha\n"
		"end_header\n"
		"0 0 0  0 0.5 1\n"
		"1 0 0  1 0 0.5\n"
		"0 1 0  0.5 1 0\n"
		"3 0 1 2  4 5 6 7\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("float vertex uchar face", mask, true, true);
	expectColor("mixed float v0", m.vert[0].C(), 0, 128, 255, 255);
	expectColor("mixed float v1", m.vert[1].C(), 255, 0, 128, 255);
	expectColor("mixed float v2", m.vert[2].C(), 128, 255, 0, 255);
	expectColor("mixed uchar face", m.face[0].C(), 4, 5, 6, 7);
}

void testIntensity()
{
	const std::string path = writePly("ply_intensity",
		std::string("ply\nformat ascii 1.0\n") +
		kTriangle +
		"property float intensity\n" +
		kFaceIndex +
		"end_header\n"
		"0 0 0  1\n"
		"1 0 0  1\n"
		"0 1 0  1\n"
		"3 0 1 2\n");
	if (path.empty())
		return;

	PlyMesh m;
	int mask = 0;
	if (!loadPly(path, m, mask))
		return;
	expectMask("intensity", mask, true, false);
	// SetGrayShade(1) imports Color4<float>(1,1,1,1) as 255 on each channel.
	expectColor("intensity v0", m.vert[0].C(), 255, 255, 255, 255);
}

} // namespace

int main()
{
	testBothFloat();
	testVertexFloatOnly();
	testFaceFloatOnly();
	testUcharBoth();
	testMixedUcharVertexFloatFace();
	testMixedFloatVertexUcharFace();
	testIntensity();
	if (g_failures != 0) {
		std::cerr << g_failures << " failure(s)\n";
		return 1;
	}
	std::cout << "ply float color tests passed\n";
	return 0;
}
