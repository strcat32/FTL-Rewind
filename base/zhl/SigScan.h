#pragma once

#include <vector>
#include <list>
#include <stddef.h>

class SigScan
{
public:
	class Match
	{
	public:
		Match(short b, short n) : address(0), begin(b), length(n) {}
		~Match() {}

		unsigned char *address;
		short begin;
		short length;
	};

	typedef void (*Callback)(SigScan *scan);

private:
	static unsigned char *s_pBase;
	static size_t s_iBaseLen;
	static unsigned char *s_pImage;   // the executable's base: an "@<rva>" signature is an address relative to it
	static unsigned char *s_pLastStartAddress;
	static unsigned char *s_pLastAddress;
	static std::list<Match>& s_lastMatches() {
        static std::list<Match> s_lastMatches;
        return s_lastMatches;
	}

private:
	size_t m_iLength;
	unsigned char *m_sig;
	unsigned char *m_mask;
	std::list<Match> m_matches;

	bool m_bNoReturnSeek;
	bool m_bStartFromLastAddress;
	const char *m_alternative;  // For OR patterns: "pattern1|pattern2"

	unsigned char *m_pAddress;
	int m_dist;
	// FTL: Rewind: "@<rva>" (hexadecimal): no scan, the address itself, for a build whose function lists come from
	// its symbols (tools/port-lists.py).
	bool m_bAddress;
	size_t m_rva;

public:
	SigScan(const char *sig);
	~SigScan();

	bool Scan(Callback callback = NULL);

	void *GetAddress() const {return m_pAddress;}
	template <class T> T GetAddress() const
	{
		return reinterpret_cast<T>(m_pAddress);
	}
	int GetDistance() const {return m_dist;}

	int GetMatchCount() const {return m_matches.size();}
	const Match &GetMatch(int i = 0) const
	{
		auto it = m_matches.cbegin();
		for( ; i && it != m_matches.cend() ; ++it, --i);
		return *it;
	}

public:
	static void *GetBaseAddress() {return (void*)s_pBase;}
	static void *GetImageBase() {return (void*)s_pImage;}
	bool IsAddress() const {return m_bAddress;}
	static size_t GetBaseLength() {return s_iBaseLen;}
	static void Init();
#ifdef ZHL_OFFLINE_SCAN
	static void InitFromBuffer(unsigned char *code, size_t len);  // code section read from disk
#endif
};
