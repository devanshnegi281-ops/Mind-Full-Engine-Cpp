# Architecture
Core (no terminal/HTTP types): Video, Json, Process, MetadataExtractor, VideoLibraryScanner,
TextPreprocessor, Trie, ContentAnalyzer (filter + score, separate methods), RankingEngine,
MaxHeap, FeedManager, SessionManager/BreakController, Config. CLI = main.cpp (thin).
Flow: scan -> analyze (filter, score) -> rank eligible only via MaxHeap -> FeedManager -> SessionManager.
A future API/UI links `mfe_core` and calls these services; results are plain structs.
