# Mind-Full-Engine-Cpp
Mindful Feed Engine is a C++-based welfare-first content recommendation system designed to encourage mindful digital consumption. Unlike traditional recommendation engines that maximize engagement, this project prioritizes useful and meaningful content through intelligent filtering, scoring, ranking, and session management mechanisms.

# Problem Statement
Modern content platforms often prioritize watch time and engagement, which can lead to excessive scrolling and consumption of low-value content.

Mindful Feed Engine aims to:

1. Promote educational and meaningful content.
2. Reduce exposure to distracting or low-value content.
3. Encourage healthier digital consumption habits.
4. Provide a transparent and configurable recommendation pipeline.

# Features
# I. Content Filtering
1. Trie-based keyword and phrase filtering.
2. Detection of configured unwanted content.
3. Fast pattern matching for large content datasets.
# II. Nutritional Scoring Engine
1. Evaluates content using multiple quality indicators:
Metadata Completeness, Category Relevance, Freshness Analysis, Caption Quality, Informational Value
2. Generates a final Nutritional Score for each video.
# III. Intelligent Ranking
1. Max Heap–based ranking system.
2. Prioritizes high-quality content.
3. Efficient retrieval of top recommendations.
# IV. Text Processing
1. Subtitle and caption preprocessing.
2. Text normalization and cleaning.
3. Word-count and content-density analysis.
# V. Feed Management
1. Prevents duplicate recommendations.
2. Maintains recommendation flow using queue-based mechanisms.
# VI. Session Control
1. Token-based session management.
2. Encourages mindful viewing by limiting excessive consumption.

# Technology Stack
1. C++
2. Object-Oriented Programming (OOP)
3. Trie Data Structure
4. Max Heap
5. Queue (FIFO)
6. Hash Maps
7. STL Containers
8. JSON Configuration

# Project Architecture
Video Library -> Content Filtering (Trie) ->Text Processing -> Nutritional Scoring Engine -> Ranking Engine (Max Heap) -> Feed Manager -> Session Manager -> Recommended Content Feed

# My Contributions
1. Developed key components of the Nutritional Scoring Engine.
2. Implemented content analysis and weighted scoring logic.
3. Built subtitle parsing and text-normalization utilities.
4. Contributed to feed management and recommendation workflows.
5. Applied OOP principles to create modular and maintainable backend components.

# Future Enhancements
1. AI-powered content analysis.
2. Personalized user profiles.
3. Real-time recommendation updates.
4. Advanced NLP-based content understanding.
5. Web-based dashboard and analytics.
