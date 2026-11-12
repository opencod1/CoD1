/*
 * GenericParser2 (Raven): the parse tree the .efx parsers walk.
 */

#if !defined(GENERICPARSER2_H_INC)
#define GENERICPARSER2_H_INC

#include <stddef.h>

#define MAX_TOKEN_SIZE	1024

class CTextPool;
class CGPObject;

class CTextPool
{
private:
	char		*mPool;
	CTextPool	*mNext;
	int			mSize;
	int			mUsed;

public:
	CTextPool( int initSize = 10240 );
	~CTextPool();
	static void	*operator new( size_t size );
	static void	operator delete( void *block );

	CTextPool	*GetNext();
	CTextPool	*SetNext( CTextPool *which );
	char		*AllocText( char *text, bool addNULL = true, CTextPool **poolPtr = 0 );
};

void CleanTextPool( CTextPool *pool );

class CGPObject
{
protected:
	const char	*mName;
	CGPObject	*mNext;
	CGPObject	*mInOrderNext;
	CGPObject	*mInOrderPrevious;

public:
	CGPObject( const char *initName );
	static void	*operator new( size_t size );
	static void	operator delete( void *block );

	const char	*GetName()		{ return mName; }
	CGPObject	*GetNext()		{ return mNext; }
	CGPObject	*SetNext( CGPObject *which );
	CGPObject	*GetInOrderNext();
	CGPObject	*SetInOrderNext( CGPObject *which );
	CGPObject	*SetInOrderPrevious( CGPObject *which );
	bool		WriteText( CTextPool **textPool, const char *text );
};

class CGPValue : public CGPObject
{
private:
	CGPObject	*mList;

public:
	CGPValue( const char *initName, const char *initValue = 0 );
	~CGPValue();

	CGPValue	*GetNext()		{ return (CGPValue *)mNext; }
	CGPObject	*GetList()		{ return mList; }
	CGPValue	*Duplicate( CTextPool **textPool = 0 );
	bool		IsList();
	const char	*GetTopValue();
	void		AddValue( const char *newValue, CTextPool **textPool = 0 );
	bool		Parse( char **dataPtr, CTextPool **textPool );
	bool		Write( CTextPool **textPool, int depth );
};

class CGPGroup : public CGPObject
{
private:
	CGPValue	*mPairs;
	CGPValue	*mInOrderPairs;
	CGPValue	*mCurrentPair;
	CGPGroup	*mSubGroups;
	CGPGroup	*mInOrderSubGroups;
	CGPGroup	*mCurrentSubGroup;
	CGPGroup	*mParent;
	bool		mWriteable;

	void		SortObject( CGPObject *object, CGPObject **unsortedList, CGPObject **sortedList, CGPObject **lastObject );

public:
	CGPGroup( const char *initName = "Top Level", CGPGroup *initParent = 0 );
	~CGPGroup();

	CGPGroup	*GetNext()		{ return (CGPGroup *)mNext; }
	CGPValue	*GetPairs()		{ return mPairs; }
	CGPGroup	*GetSubGroups()	{ return mSubGroups; }
	CGPGroup	*SetWriteable( bool writeable );
	int			GetNumSubGroups();
	int			GetNumPairs();
	void		Clean();
	CGPGroup	*Duplicate( CTextPool **textPool = 0, CGPGroup *initParent = 0 );
	CGPValue	*AddPair( const char *name, const char *value, CTextPool **textPool = 0 );
	void		AddPair( CGPValue *NewPair );
	CGPGroup	*AddGroup( const char *name, CTextPool **textPool = 0 );
	void		AddGroup( CGPGroup *NewGroup );
	CGPGroup	*FindSubGroup( const char *name );
	bool		Parse( char **dataPtr, CTextPool **textPool );
	bool		Write( CTextPool **textPool, int depth );
	CGPValue	*FindPair( const char *key );
	const char	*FindPairValue( const char *key, const char *defaultVal = 0 );
};

class CGenericParser2
{
private:
	CGPGroup	mTopLevel;
	CTextPool	*mTextPool;
	bool		mWriteable;

public:
	CGenericParser2();
	~CGenericParser2();

	CGenericParser2	*SetWriteable( bool writeable );
	CGPGroup		*GetBaseParseGroup() { return &mTopLevel; }
	bool			Parse( char **dataPtr, bool cleanFirst = true, bool writeable = false );
	void			Clean();
	bool			Write( CTextPool *textPool );
};

#endif // GENERICPARSER2_H_INC
