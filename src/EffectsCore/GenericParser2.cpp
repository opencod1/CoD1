extern "C" {
#include "../qcommon/qcommon.h"
}

#include "GenericParser2.h"

char *GetToken( char **text, bool allowLineBreaks, bool readUntilEOL = false );

static char token[ MAX_TOKEN_SIZE ];

CTextPool *CTextPool::GetNext()
{
	return mNext;
}

CTextPool *CTextPool::SetNext( CTextPool *which )
{
	mNext = which;
	return this;
}

void *CTextPool::operator new( size_t size )
{
	return Z_MallocInternal(size);
}

void CTextPool::operator delete( void *block )
{
	Z_FreeInternal( block );
}

CGPObject *CGPObject::SetNext( CGPObject *which )
{
	mNext = which;
	return this;
}

CGPObject *CGPObject::GetInOrderNext()
{
	return mInOrderNext;
}

CGPObject *CGPObject::SetInOrderNext( CGPObject *which )
{
	mInOrderNext = which;
	return this;
}

CGPObject *CGPObject::SetInOrderPrevious( CGPObject *which )
{
	mInOrderPrevious = which;
	return this;
}

void *CGPObject::operator new( size_t size )
{
	return Z_MallocInternal(size);
}

void CGPObject::operator delete( void *block )
{
	Z_FreeInternal( block );
}

CGPGroup *CGPGroup::SetWriteable( bool writeable )
{
	mWriteable = writeable;
	return this;
}

CGenericParser2 *CGenericParser2::SetWriteable( bool writeable )
{
	mWriteable = writeable;
	return this;
}

/* A quoted string is one token, except when reading to end of line. */
char *GetToken( char **text, bool allowLineBreaks, bool readUntilEOL )
{
	char *pointer = *text;
	int   length = 0;
	char  c = 0;
	char  foundLineBreak;

	token[0] = 0;
	if ( !pointer )
	{
		return token;
	}

	while ( 1 )
	{
		/* skip white space */
		foundLineBreak = 0;
		while ( 1 )
		{
			c = *pointer;
			if ( c > ' ' )
			{
				break;
			}
			if ( !c )
			{
				*text = 0;
				return token;
			}
			if ( c == '\n' )
			{
				foundLineBreak = 1;
			}
			pointer++;
		}
		if ( foundLineBreak && !allowLineBreaks )
		{
			*text = pointer;
			return token;
		}

		c = *pointer;
		if ( c == '/' && pointer[1] == '/' )
		{  /* skip // comments */
			pointer += 2;
			while ( *pointer && *pointer != '\n' )
			{
				pointer++;
			}
		}
		else if ( c == '/' && pointer[1] == '*' )
		{  /* skip slash-star comments */
			pointer += 2;
			while ( *pointer && ( *pointer != '*' || pointer[1] != '/' ) )
			{
				pointer++;
			}
			if ( *pointer )
			{
				pointer += 2;
			}
		}
		else
		{  /* found the start of a token */
			break;
		}
	}

	if ( c == '\"' && !readUntilEOL )
	{  /* handle a string */
		pointer++;
		while ( 1 )
		{
			c = *pointer++;
			if ( c == '\"' )
			{
				break;
			}
			else if ( !c )
			{
				break;
			}
			else if ( length < MAX_TOKEN_SIZE )
			{
				token[length++] = c;
			}
		}
	}
	else if ( readUntilEOL )
	{
		/* absorb all characters until EOL */
		while ( c != '\n' && c != '\r' )
		{
			if ( c == '/' && ( ( *( pointer + 1 ) ) == '/' || ( *( pointer + 1 ) ) == '*' ) )
			{
				break;
			}

			if ( length < MAX_TOKEN_SIZE )
			{
				token[length++] = c;
			}
			pointer++;
			c = *pointer;
		}
		/* remove trailing white space */
		while ( length && token[length - 1] < ' ' )
		{
			length--;
		}
	}
	else
	{
		while ( c > ' ' )
		{
			if ( length < MAX_TOKEN_SIZE )
			{
				token[length++] = c;
			}
			pointer++;
			c = *pointer;
		}
	}

	if ( token[0] == '\"' )
	{  /* strip the quotes of a quoted value read to end of line */
		length--;
		memmove( token, token + 1, length );
		if ( length && token[length - 1] == '\"' )
		{
			length--;
		}
	}
	if ( length >= MAX_TOKEN_SIZE )
	{
		length = 0;
	}
	token[length] = 0;
	*text = pointer;

	return token;
}

CTextPool::CTextPool( int initSize ) :
	mNext( 0 ),
	mSize( initSize ),
	mUsed( 0 )
{
	mPool = (char *)Z_MallocInternal( initSize );
}

CTextPool::~CTextPool()
{
	Z_FreeInternal( mPool );
}

/*
 * Copies text (and, with addNULL, one more NUL) into this pool.  When it does
 * not fit and poolPtr is given, a new pool of the same size is chained after
 * *poolPtr, becomes *poolPtr and takes the text; without poolPtr it fails (NULL).
 */
char *CTextPool::AllocText( char *text, bool addNULL, CTextPool **poolPtr )
{
	int length = (int)strlen( text ) + ( addNULL ? 1 : 0 );

	if ( mUsed + length + 1 > mSize )   /* the extra 1 puts a NUL on the end */
	{
		if ( poolPtr )
		{
			( *poolPtr )->SetNext( new CTextPool( mSize ) );
			*poolPtr = ( *poolPtr )->GetNext();
			return ( *poolPtr )->AllocText( text, addNULL );
		}
		return NULL;
	}

	strcpy( mPool + mUsed, text );
	mUsed += length;
	mPool[mUsed] = 0;
	return mPool + mUsed - length;
}

void CleanTextPool( CTextPool *pool )
{
	CTextPool *next;

	while ( pool )
	{
		next = pool->GetNext();
		delete pool;
		pool = next;
	}
}

CGPObject::CGPObject( const char *initName ) :
	mName( initName ),
	mNext( 0 ),
	mInOrderNext( 0 ),
	mInOrderPrevious( 0 )
{
}

bool CGPObject::WriteText( CTextPool **textPool, const char *text )
{
	if ( strchr( text, ' ' ) || !text[0] )
	{
		( *textPool )->AllocText( "\"", false, textPool );
		( *textPool )->AllocText( (char *)text, false, textPool );
		( *textPool )->AllocText( "\"", false, textPool );
	}
	else
	{
		( *textPool )->AllocText( (char *)text, false, textPool );
	}

	return true;
}

CGPValue::CGPValue( const char *initName, const char *initValue ) :
	CGPObject( initName ),
	mList( 0 )
{
	if ( initValue )
		AddValue( initValue );
}

CGPValue::~CGPValue()
{
	CGPObject *next;

	while ( mList )
	{
		next = mList->GetNext();
		delete mList;
		mList = next;
	}
}

/* a new value with the same name and a copy of every entry in its list, the
 * names copied into the text pool when one is given. */
CGPValue *CGPValue::Duplicate( CTextPool **textPool )
{
	CGPValue    *newValue;
	CGPObject   *iterator;
	const char  *name;

	if ( textPool )
		name = ( *textPool )->AllocText( (char *)mName, true, textPool );
	else
		name = mName;

	newValue = new CGPValue( name );
	iterator = mList;
	while ( iterator )
	{
		if ( textPool )
			name = ( *textPool )->AllocText( (char *)iterator->GetName(), true, textPool );
		else
			name = iterator->GetName();

		newValue->AddValue( name );
		iterator = iterator->GetNext();
	}
	return newValue;
}

bool CGPValue::IsList()
{
	if ( !mList || !mList->GetNext() )
		return false;

	return true;
}

const char *CGPValue::GetTopValue()
{
	if ( mList )
		return mList->GetName();

	return 0;
}

void CGPValue::AddValue( const char *newValue, CTextPool **textPool )
{
	if ( textPool )
		newValue = ( *textPool )->AllocText( (char *)newValue, true, textPool );

	if ( mList == 0 )
	{
		mList = new CGPObject( newValue );
		mList->SetInOrderNext( mList );
	}
	else
	{
		mList->GetInOrderNext()->SetNext( new CGPObject( newValue ) );
		mList->SetInOrderNext( mList->GetInOrderNext()->GetNext() );
	}
}

bool CGPValue::Parse( char **dataPtr, CTextPool **textPool )
{
	char       *token;
	const char *value;

	while ( 1 )
	{
		token = GetToken( dataPtr, true, true );

		if ( !token[0] )
		{
			/* end of data - error! */
			return false;
		}
		else if ( !stricmp( token, "]" ) )
		{
			/* ending brace for this list */
			break;
		}

		value = ( *textPool )->AllocText( token, true, textPool );
		AddValue( value );
	}

	return true;
}

bool CGPValue::Write( CTextPool **textPool, int depth )
{
	CGPObject *next;
	int        i;

	if ( !mList )
		return true;

	for ( i = 0; i < depth; i++ )
		( *textPool )->AllocText( "\t", false, textPool );

	WriteText( textPool, mName );

	if ( !mList->GetNext() )
	{
		( *textPool )->AllocText( "\t\t", false, textPool );
		mList->WriteText( textPool, mList->GetName() );
		( *textPool )->AllocText( "\r\n", false, textPool );
	}
	else
	{
		( *textPool )->AllocText( "\r\n", false, textPool );

		for ( i = 0; i < depth; i++ )
			( *textPool )->AllocText( "\t", false, textPool );
		( *textPool )->AllocText( "[\r\n", false, textPool );

		next = mList;
		while ( next )
		{
			for ( i = 0; i < depth + 1; i++ )
				( *textPool )->AllocText( "\t", false, textPool );
			mList->WriteText( textPool, next->GetName() );
			( *textPool )->AllocText( "\r\n", false, textPool );

			next = next->GetNext();
		}

		for ( i = 0; i < depth; i++ )
			( *textPool )->AllocText( "\t", false, textPool );
		( *textPool )->AllocText( "]\r\n", false, textPool );
	}

	return true;
}

CGPGroup::CGPGroup( const char *initName, CGPGroup *initParent ) :
	CGPObject( initName ),
	mPairs( 0 ),
	mInOrderPairs( 0 ),
	mCurrentPair( 0 ),
	mSubGroups( 0 ),
	mInOrderSubGroups( 0 ),
	mCurrentSubGroup( 0 ),
	mParent( initParent ),
	mWriteable( false )
{
}

CGPGroup::~CGPGroup()
{
	Clean();
}

int CGPGroup::GetNumSubGroups()
{
	int        count;
	CGPGroup  *group;

	count = 0;
	group = mSubGroups;

	do
	{
		count++;
		group = group->GetNext();
	}
	while ( group );

	return count;
}

int CGPGroup::GetNumPairs()
{
	int        count;
	CGPValue  *pair;

	count = 0;
	pair = mPairs;

	do
	{
		count++;
		pair = pair->GetNext();
	}
	while ( pair );

	return count;
}

void CGPGroup::Clean()
{
	while ( mPairs )
	{
		mCurrentPair = mPairs->GetNext();
		delete mPairs;
		mPairs = mCurrentPair;
	}

	while ( mSubGroups )
	{
		mCurrentSubGroup = mSubGroups->GetNext();
		delete mSubGroups;
		mSubGroups = mCurrentSubGroup;
	}

	mPairs = mInOrderPairs = mCurrentPair = 0;
	mSubGroups = mInOrderSubGroups = mCurrentSubGroup = 0;
	mParent = 0;
	mWriteable = false;
}

CGPGroup *CGPGroup::Duplicate( CTextPool **textPool, CGPGroup *initParent )
{
	CGPGroup   *newGroup, *subSub, *newSub;
	CGPValue   *newPair, *subPair;
	const char *name;

	if ( textPool )
		name = ( *textPool )->AllocText( (char *)mName, true, textPool );
	else
		name = mName;

	newGroup = new CGPGroup( name );

	subSub = mSubGroups;
	while ( subSub )
	{
		newSub = subSub->Duplicate( textPool, newGroup );
		newGroup->AddGroup( newSub );

		subSub = subSub->GetNext();
	}

	subPair = mPairs;
	while ( subPair )
	{
		newPair = subPair->Duplicate( textPool );
		newGroup->AddPair( newPair );

		subPair = subPair->GetNext();
	}

	return newGroup;
}

void CGPGroup::SortObject( CGPObject *object, CGPObject **unsortedList, CGPObject **sortedList, CGPObject **lastObject )
{
	CGPObject *test;
	CGPObject *last;

	if ( !*unsortedList )
	{
		*unsortedList = *sortedList = object;
	}
	else
	{
		( *lastObject )->SetNext( object );

		/* walk the alphabetically ordered list; insert before the first larger name */
		test = *sortedList;
		last = NULL;
		while ( test )
		{
			if ( stricmp( object->GetName(), test->GetName() ) < 0 )
				break;
			last = test;
			test = test->GetInOrderNext();
		}

		if ( test )
		{
			test->SetInOrderPrevious( object );
			object->SetInOrderNext( test );
		}
		if ( last )
		{
			last->SetInOrderNext( object );
			object->SetInOrderPrevious( last );
		}
		else
		{
			*sortedList = object;
		}
	}

	*lastObject = object;
}

CGPValue *CGPGroup::AddPair( const char *name, const char *value, CTextPool **textPool )
{
	CGPValue *newPair;

	if ( textPool )
	{
		name = ( *textPool )->AllocText( (char *)name, true, textPool );
		if ( value )
			value = ( *textPool )->AllocText( (char *)value, true, textPool );
	}

	newPair = new CGPValue( name, value );

	AddPair( newPair );
	return newPair;
}

void CGPGroup::AddPair( CGPValue *NewPair )
{
	SortObject( NewPair, (CGPObject **)&mPairs, (CGPObject **)&mInOrderPairs, (CGPObject **)&mCurrentPair );
}

CGPGroup *CGPGroup::AddGroup( const char *name, CTextPool **textPool )
{
	CGPGroup *newGroup;

	if ( textPool )
		name = ( *textPool )->AllocText( (char *)name, true, textPool );

	newGroup = new CGPGroup( name );

	AddGroup( newGroup );
	return newGroup;
}

void CGPGroup::AddGroup( CGPGroup *NewGroup )
{
	SortObject( NewGroup, (CGPObject **)&mSubGroups, (CGPObject **)&mInOrderSubGroups, (CGPObject **)&mCurrentSubGroup );
}

CGPGroup *CGPGroup::FindSubGroup( const char *name )
{
	CGPGroup *group;

	group = mSubGroups;
	while ( group )
	{
		if ( !stricmp( name, group->GetName() ) )
			return group;

		group = group->GetNext();
	}

	return NULL;
}

bool CGPGroup::Parse( char **dataPtr, CTextPool **textPool )
{
	char     *token;
	char      lastToken[MAX_TOKEN_SIZE];
	CGPGroup *newSubGroup;
	CGPValue *newPair;

	while ( 1 )
	{
		token = GetToken( dataPtr, true );

		if ( !token[0] )
		{
			/* end of data - error! */
			if ( mParent )
				return false;
			else
				break;
		}
		else if ( !stricmp( token, "}" ) )
		{
			/* ending brace for this group */
			break;
		}

		strcpy( lastToken, token );

		/* read ahead to see what we are doing */
		token = GetToken( dataPtr, true, true );
		if ( !stricmp( token, "{" ) )
		{
			/* new sub group */
			newSubGroup = AddGroup( lastToken, textPool );
			newSubGroup->SetWriteable( mWriteable );
			if ( !newSubGroup->Parse( dataPtr, textPool ) )
				return false;
		}
		else if ( !stricmp( token, "[" ) )
		{
			/* new pair list */
			newPair = AddPair( lastToken, 0, textPool );
			if ( !newPair->Parse( dataPtr, textPool ) )
				return false;
		}
		else
		{
			/* new pair */
			AddPair( lastToken, token, textPool );
		}
	}

	return true;
}

bool CGPGroup::Write( CTextPool **textPool, int depth )
{
	int         i;
	CGPValue   *mPair = mPairs;
	CGPGroup   *mSubGroup = mSubGroups;

	if ( depth >= 0 )
	{
		for ( i = 0; i < depth; i++ )
			( *textPool )->AllocText( "\t", false, textPool );

		WriteText( textPool, mName );
		( *textPool )->AllocText( "\r\n", false, textPool );

		for ( i = 0; i < depth; i++ )
			( *textPool )->AllocText( "\t", false, textPool );
		( *textPool )->AllocText( "{\r\n", false, textPool );
	}

	while ( mPair )
	{
		mPair->Write( textPool, depth + 1 );
		mPair = mPair->GetNext();
	}

	while ( mSubGroup )
	{
		mSubGroup->Write( textPool, depth + 1 );
		mSubGroup = mSubGroup->GetNext();
	}

	if ( depth >= 0 )
	{
		for ( i = 0; i < depth; i++ )
			( *textPool )->AllocText( "\t", false, textPool );
		( *textPool )->AllocText( "}\r\n", false, textPool );
	}
	return true;
}

CGPValue *CGPGroup::FindPair( const char *key )
{
	CGPValue *pair = mPairs;

	while ( pair )
	{
		if ( !stricmp( pair->GetName(), key ) )
			return pair;

		pair = pair->GetNext();
	}

	return 0;
}

const char *CGPGroup::FindPairValue( const char *key, const char *defaultVal )
{
	CGPValue *pair = FindPair( key );

	if ( pair )
		return pair->GetTopValue();

	return defaultVal;
}

CGenericParser2::CGenericParser2() :
	mTextPool( 0 ),
	mWriteable( false )
{
}

CGenericParser2::~CGenericParser2()
{
	Clean();
}

bool CGenericParser2::Parse( char **dataPtr, bool cleanFirst, bool writeable )
{
	CTextPool *topPool;

	if ( cleanFirst )
		Clean();

	if ( !mTextPool )
		mTextPool = new CTextPool;

	SetWriteable( writeable );
	mTopLevel.SetWriteable( writeable );
	topPool = mTextPool;
	return mTopLevel.Parse( dataPtr, &topPool );
}

void CGenericParser2::Clean()
{
	mTopLevel.Clean();

	CleanTextPool( mTextPool );
	mTextPool = NULL;
}

bool CGenericParser2::Write( CTextPool *textPool )
{
	return mTopLevel.Write( &textPool, -1 );
}
