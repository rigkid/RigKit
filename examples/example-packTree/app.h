#pragma once

#include "core/U_core.h"

#include <entt/entt.hpp>
#include <memory>
#include <string>
#include <vector>

namespace rigkit {
class rigPdfWrite;
class rigProject;
} // namespace rigkit

class PackTreeApp : public rigkit::IApp {
  public:
	enum class ViewMode { Book, Scroll };

	PackTreeApp();
	~PackTreeApp() override;
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override;
	void draw() override {}

	ViewMode viewMode() const { return m_viewMode; }
	void setViewMode(ViewMode mode);

	bool showOptional() const { return m_showOptional; }
	void setShowOptional(bool show);

	bool allEdges() const { return m_allEdges; }
	void setAllEdges(bool all);

	int pageIndex() const { return m_pageIndex; }
	int pageCount() const;
	std::vector<entt::entity> sortedPages() const;
	entt::entity activePage() const;
	void showPage(int index);

	bool fitRequested() const { return m_fitRequested; }
	void requestFit() { m_fitRequested = true; }
	void clearFitRequest() { m_fitRequested = false; }

	float lastZoomScale() const { return m_lastZoomScale; }
	void setLastZoomScale(float scale) { m_lastZoomScale = scale; }

	bool exportAll();
	const std::string& exportDir() const { return m_exportDir; }
	const std::string& packsDirResolved() const { return m_packsDirResolved; }
	const std::string& lastExportNote() const { return m_lastExportNote; }
	size_t packCount() const { return m_packCount; }
	size_t hardEdgeCount() const { return m_hardEdgeCount; }
	size_t optEdgeCount() const { return m_optEdgeCount; }

  private:
	struct ScanData;

	void rebuildActiveView();
	void wireHostUi();

	bool m_smoke = false;
	bool m_smokeUi = false;
	int m_smokeFrames = 0;
	bool m_cli = false;
	bool m_allEdges = false;
	bool m_showOptional = true;
	ViewMode m_viewMode = ViewMode::Book;
	int m_pageIndex = 0;
	bool m_fitRequested = true;
	float m_lastZoomScale = 1.f;
	std::string m_packsDir;
	std::string m_packsDirResolved;
	std::string m_outDir;
	std::string m_exportDir;
	std::string m_lastExportNote;
	size_t m_packCount = 0;
	size_t m_hardEdgeCount = 0;
	size_t m_optEdgeCount = 0;
	std::unique_ptr<ScanData> m_scan;
	std::shared_ptr<rigkit::rigProject> m_projectPack;
	std::shared_ptr<rigkit::rigPdfWrite> m_pdfPack;
};

