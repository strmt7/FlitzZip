# Original nonshipping fixed installed SDK RTF lexical and structural-context census.
# No text interpretation, raw legal text, rendering, or governing-terms match.
Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$WarningPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$script:Phase = 'entry'
$script:Role = 'none'
$script:Image = $null
$script:Bundle = $null
$script:RegistryCandidate = $null
$script:MakeAppx = $null
$script:MakeAppxHeld = $null
$script:PureControls = $null
$script:LicenseIdentity = $null
$script:Census = $null
$script:ContextControls = $null
$script:ContextObservation = $null
$script:ContextPredicate = 'UNASSESSED'
$script:Notice = $null
$script:PostFailures = [Collections.Generic.List[string]]::new()
$Sdk = 'C:\Program Files (x86)\Windows Kits\10'
$SdkFamily = '10.0.26100.0'
$SdkDisplay = '10.1.26100.9457'
$MakeAppxPath = [IO.Path]::Combine($Sdk,'bin',$SdkFamily,'x64','makeappx.exe')
$LicenseDirectory = [IO.Path]::Combine($Sdk,'Licenses',$SdkFamily)
$LicensePath = [IO.Path]::Combine($LicenseDirectory,'sdk_license.rtf')
$NoticePath = [IO.Path]::Combine($LicenseDirectory,'sdk_third_party_notices.rtf')
$ProtectedRoot = 'C:\Program Files (x86)'
$RegistryLiteral = [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames
$GuidName = '^\{[0-9A-Fa-f]{8}-(?:[0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}\}$'
$BundleCachePattern = '^C:\\ProgramData\\Package Cache\\' +
    '\{[0-9A-Fa-f]{8}-(?:[0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}\}\\sdksetup\.exe$'
$Owners = @(
    'S-1-5-18',
    'S-1-5-32-544',
    'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'
)
$StockPsRoot='C:\Program Files\PowerShell\7'
$StockModules=[IO.Path]::Combine($StockPsRoot,'Modules')
$UtilityManifest=[IO.Path]::Combine($StockModules,'Microsoft.PowerShell.Utility','Microsoft.PowerShell.Utility.psd1')
$UtilityAssembly=[IO.Path]::Combine($StockPsRoot,'Microsoft.PowerShell.Commands.Utility.dll')
$script:ModuleHolds=[Collections.Generic.List[object]]::new()
$script:ModuleRows=[Collections.Generic.List[object]]::new()
$script:UtilityManifestProfile='UNASSESSED'
$script:UtilityAddType=$null
$script:UtilityImportAttempted=$false
$script:UtilityImportReturned=$false
$script:UtilityCommandAdmitted=$false
$script:OriginalCompileAttempted=$false
$script:OriginalCompileReturned=$false
$script:OriginalHelperAdmitted=$false
$script:UtilityManifestControls=$null

function Assert-CensusPredicate([bool]$Condition) {
    if (!$Condition) { throw [InvalidOperationException]::new('fixed stock observation HOLD') }
}

function Assert-PlainPath([string]$Path, [bool]$Directory) {
    Assert-CensusPredicate ([IO.Path]::IsPathFullyQualified($Path) -and [IO.Path]::GetFullPath($Path) -ceq $Path)
    Assert-CensusPredicate ($Path -ceq $ProtectedRoot -or
        $Path.StartsWith($ProtectedRoot + '\',[StringComparison]::Ordinal))
    $attrs = [IO.File]::GetAttributes($Path)
    Assert-CensusPredicate (($attrs -band [IO.FileAttributes]::ReparsePoint) -eq 0)
    Assert-CensusPredicate ((($attrs -band [IO.FileAttributes]::Directory) -ne 0) -eq $Directory)
    $d = [IO.Directory]::GetParent($Path)
    while ($null -ne $d) {
        $attrs = [IO.File]::GetAttributes($d.FullName)
        Assert-CensusPredicate (($attrs -band [IO.FileAttributes]::Directory) -ne 0 -and
            ($attrs -band [IO.FileAttributes]::ReparsePoint) -eq 0)
        $d = $d.Parent
    }
}

function Assert-ProtectedAcl([string]$Path) {
    $info = if ([IO.File]::GetAttributes($Path) -band [IO.FileAttributes]::Directory) {
        [IO.DirectoryInfo]::new($Path)
    } else { [IO.FileInfo]::new($Path) }
    if ($info -is [IO.FileInfo]) {
        $acl = [IO.FileSystemAclExtensions]::GetAccessControl([IO.FileInfo]$info)
    } else {
        $acl = [IO.FileSystemAclExtensions]::GetAccessControl([IO.DirectoryInfo]$info)
    }
    $owner = $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    Assert-CensusPredicate ($owner -cin $Owners)
    $rules = @($acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier]))
    Assert-CensusPredicate ($rules.Count -gt 0 -and $rules.Count -le 256)
    $mask = [int64](
        [Security.AccessControl.FileSystemRights]::WriteData -bor
        [Security.AccessControl.FileSystemRights]::AppendData -bor
        [Security.AccessControl.FileSystemRights]::WriteExtendedAttributes -bor
        [Security.AccessControl.FileSystemRights]::WriteAttributes -bor
        [Security.AccessControl.FileSystemRights]::DeleteSubdirectoriesAndFiles -bor
        [Security.AccessControl.FileSystemRights]::Delete -bor
        [Security.AccessControl.FileSystemRights]::ChangePermissions -bor
        [Security.AccessControl.FileSystemRights]::TakeOwnership
    ) -bor 0x50000000
    foreach ($rule in $rules) {
        $inheritOnly = ($rule.PropagationFlags -band
            [Security.AccessControl.PropagationFlags]::InheritOnly) -ne 0
        if (!$inheritOnly -and
            $rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and
            (([int64]$rule.FileSystemRights -band $mask) -ne 0)) {
            Assert-CensusPredicate ($rule.IdentityReference.Value -cin $Owners)
        }
    }
}

function Assert-ProtectedPath([string]$Path, [bool]$Directory) {
    Assert-PlainPath $Path $Directory
    Assert-ProtectedAcl $Path
    $d = [IO.Directory]::GetParent($Path)
    while ($null -ne $d -and ($d.FullName -ceq $ProtectedRoot -or
        $d.FullName.StartsWith($ProtectedRoot + '\',[StringComparison]::Ordinal))) {
        Assert-ProtectedAcl $d.FullName
        $d = $d.Parent
    }
}

function Initialize-HandleObserver {
    # Original in-process C# interop and lexical helper only. No output assembly or child executable.
    $source = @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public static class FlitzMsixStockFileIdentity
{
    [StructLayout(LayoutKind.Sequential)]
    public struct FileTime { public uint Low; public uint High; }
    [StructLayout(LayoutKind.Sequential)]
    public struct FileInfo
    {
        public uint Attributes;
        public FileTime Creation;
        public FileTime Access;
        public FileTime Write;
        public uint Volume;
        public uint SizeHigh;
        public uint SizeLow;
        public uint Links;
        public uint IndexHigh;
        public uint IndexLow;
    }
    [DllImport("kernel32.dll", ExactSpelling = true, SetLastError = true)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool GetFileInformationByHandle(SafeFileHandle handle, out FileInfo value);
}

public static class FlitzSdkRtfCensus
{
    // Bounded lexical census, not a document renderer, text extractor, or legal interpreter.
    public const int BodyLimit = 1048576;
    public const int DepthLimit = 128;
    public const int TokenLimit = 300000;
    public const int DistinctLimit = 512;
    private const int ParameterLimit = 128;

    private static readonly System.Collections.Generic.HashSet<string> Destinations =
        new System.Collections.Generic.HashSet<string>(new string[] {
            "fonttbl","colortbl","stylesheet","listtable","listoverridetable","listtext","pntext",
            "header","headerl","headerr","headerf","footer","footerl","footerr","footerf",
            "footnote","annotation","info","title","subject","author","generator","comment",
            "filetbl","file","fontemb","fontfile","pict","object","objdata","objclass","objname",
            "objalias","objsect","objtime","result","shp","shpinst","shprslt","field","fldinst","fldrslt",
            "formfield","datafield","datastore","themedata","colorschememapping","xmlnstbl","xmlopen",
            "xmlclose","xmlattrname","xmlattrvalue","upr","ud","bkmkstart","bkmkend","revtable",
            "rsidtbl","latentstyles"
        },System.StringComparer.Ordinal);
    private static readonly System.Collections.Generic.HashSet<string> Known = MakeKnown();

    private static System.Collections.Generic.HashSet<string> MakeKnown()
    {
        var set = new System.Collections.Generic.HashSet<string>(Destinations,System.StringComparer.Ordinal);
        set.UnionWith(new string[] {
            "rtf","ansi","mac","pc","pca","ansicpg","cpg","fcharset","uc","u","bin","deff","deflang",
            "deflangfe","f","fs","fprq","fbias","fmodern","fnil","froman","fswiss","fscript","fdecor",
            "ftech","fbidi","falt","red","green","blue","cf","cb","highlight","par","pard","plain",
            "line","tab","page","sect","sectd","cell","row","intbl","trowd","cellx","clmgf","clmrg",
            "ql","qr","qc","qj","li","ri","fi","sb","sa","sl","slmult","tx","tqc","tqr","tqdec",
            "b","i","ul","ulnone","uld","uldb","ulw","strike","striked","caps","scaps","v","deleted",
            "revised","revauth","revdttm","insrsid","delrsid","charrsid","pararsid","rsid","rsidroot",
            "super","sub","nosupersub","lang","langfe","loch","hich","dbch","ltrch","rtlch","ltrpar",
            "rtlpar","ltrdoc","rtldoc","ltrsect","rtlsect","ltrrow","rtlrow","widctlpar","nowidctlpar",
            "keep","keepn","pagebb","outlinelevel","s","cs","ds","sbasedon","snext","additive",
            "ls","ilvl","listid","listtemplateid","listoverridecount","listoverride","list",
            "listlevel","levelnfc","levelnfcn","leveljc","leveljcn","levelfollow","levelstartat",
            "leveltext","levelnumbers","levellegal","levelnorestart","pn","pnlvl","pnstart","pntxta",
            "pntxtb","bullet","emdash","endash","emspace","enspace","qmspace","lquote","rquote",
            "ldblquote","rdblquote","zwj","zwnj","ltrmark","rtlmark","ltrsection","rtlsection",
            "paperw","paperh","margl","margr","margt","margb","gutter","headery","footery","viewkind",
            "viewscale","fet","nouicompat","formshade","noproof","kerning","expnd","expndtw","charscalex",
            "up","dn","ab","ai","af","afs","alang","acf","aul","auld","aulnone","absh","absw",
            "posx","posy","dxfrtext","dfrmtxtx","dfrmtxty","posxc","posxr","posxl","phmrg","phpg",
            "pvpara","pvmrg","pvpg","brdrb","brdrt","brdrl","brdrr","brdrs","brdrw","brdrcf",
            "pngblip","jpegblip","emfblip","wmetafile","picw","pich","picwgoal","pichgoal","picscalex",
            "picscaley","piccropl","piccropr","piccropt","piccropb","objemb","objlink","objautlink",
            "objw","objh","objscalex","objscaley","flddirty","fldlock","fldpriv","fldedit","fldalt"
        });
        return set;
    }

    private sealed class Hold : System.Exception
    {
        public readonly string Predicate;
        public Hold(string predicate) { Predicate=predicate; }
    }

    private static void Need(bool condition,string predicate)
    {
        if(!condition) throw new Hold(predicate);
    }

    private sealed class Control
    {
        public string Name;
        public string Digest;
        public int Count;
        public int First;
        public int GroupStarts;
        public int Starred;
        public int Parameters;
    }

    private sealed class Parameter
    {
        public string Name;
        public int Value;
        public int Count;
    }

    private static bool Letter(byte b)
    {
        return (b >= 65 && b <= 90) || (b >= 97 && b <= 122);
    }
    private static bool Digit(byte b) { return b >= 48 && b <= 57; }
    private static bool Hex(byte b)
    {
        return Digit(b) || (b >= 65 && b <= 70) || (b >= 97 && b <= 102);
    }
    private static bool Layout(byte b) { return b == 10 || b == 13; }
    private static bool Tail(byte b) { return Layout(b) || b == 32 || b == 9; }
    private static string Digest(byte[] bytes)
    {
        return System.Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(bytes));
    }


    // Structural lexical context only: never retain or return text bytes,
    // character values, arbitrary control names, numeric parameters, fields
    // instructions, URLs, or rendering decisions. Subtrees can overlap.
    private sealed class ContextTotals
    {
        public readonly int[] Values=new int[7];
        public void Token(int kind,int extent,bool unicode)
        {
            checked
            {
                Values[0]++;
                if(kind==7){Values[1]++;Values[2]+=extent;}
                if(kind==6)Values[3]++;
                if(unicode)Values[4]++;
                if(kind==5)Values[5]++;
                if(kind==8)Values[6]+=extent;
            }
        }
        public void Add(ContextTotals other)
        {
            checked{for(int i=0;i<Values.Length;i++)Values[i]+=other.Values[i];}
        }
        public int[] Copy(){return (int[])Values.Clone();}
    }
    private sealed class ContextFrame
    {
        public int Id,Start,End;
        public string PrefixDigest,PrefixRole;
        public bool Starred;
        public readonly ContextTotals Direct=new ContextTotals();
        public readonly ContextTotals Subtree=new ContextTotals();
    }
    private sealed class ContextTarget
    {
        public string Role;
        public int Token;
        public int[] AncestorIds;
        public string[] AncestorPrefixDigests;
        public ContextFrame Frame;
    }
    private sealed class ContextAggregate
    {
        public int Groups;
        public readonly ContextTotals Direct=new ContextTotals();
        public readonly ContextTotals Subtree=new ContextTotals();
        public void Add(ContextFrame frame)
        {
            checked{Groups++;}
            Direct.Add(frame.Direct);Subtree.Add(frame.Subtree);
        }
    }
    // Factual case-sensitive name from RTF 1.9.1 pp116 and 123: mdispDef.
    // Appendix-only lookup missed it. No actual parameter or math semantics admitted.
    private const string ResidualControlDigest=
        "113077F59F5C5133634649E6476CC6E152AB6EE4909803BFFE87A9D9A070A157";
    private const int ContextDepthLimit=8;
    private const int ContextTargetLimit=64;
    private static readonly System.Collections.Generic.HashSet<string> ContextStarred =
        new System.Collections.Generic.HashSet<string>(new string[]{
            "aftnsep","aftnsepc","bkmkend","bkmkstart","colorschememapping","cs",
            "datafield","datastore","defchp","defpap","falt","fldinst","ftnsep",
            "ftnsepc","latentstyles","listoverridetable","listtable","panose",
            "pgptbl","pnseclvl","rsidtbl","themedata","ts","userprops",
            "wgrffmtfilter","xmlnstbl"
        },System.StringComparer.Ordinal);
    private static readonly System.Collections.Generic.HashSet<string> ContextOrdinary =
        new System.Collections.Generic.HashSet<string>(new string[]{
            "rtf","fonttbl","stylesheet","colortbl","info","field","fldinst",
            "fldrslt","datafield","list","listlevel","listoverride","listtext",
            "pntext","leveltext","levelnumbers"
        },System.StringComparer.Ordinal);
    private sealed class ContextScope
    {
        private readonly string residualDigest;
        private readonly ContextFrame[] frames=new ContextFrame[ContextDepthLimit];
        private readonly System.Collections.Generic.List<ContextTarget> targets=
            new System.Collections.Generic.List<ContextTarget>();
        private readonly System.Collections.Generic.Dictionary<string,ContextAggregate> aggregates=
            new System.Collections.Generic.Dictionary<string,ContextAggregate>(System.StringComparer.Ordinal);
        private ContextFrame root;
        private int closedGroups,starredGroups,tailTokens;
        public ContextScope(string digest){residualDigest=digest;}
        public void Open(int depth,int id,int token)
        {
            Need(depth>=1 && depth<=ContextDepthLimit && frames[depth-1]==null,"CONTEXT_DEPTH_CAP");
            frames[depth-1]=new ContextFrame{Id=id,Start=token};
        }
        public void Word(int depth,int token,string name,string digest,bool first,bool starred)
        {
            ContextFrame frame=frames[depth-1];
            Need(frame!=null,"CONTEXT_FRAME");
            if(first)
            {
                Need(frame.PrefixDigest==null,"CONTEXT_PREFIX");
                frame.PrefixDigest=digest;frame.Starred=starred;
                if(starred)frame.PrefixRole=ContextStarred.Contains(name)?"STARRED/"+name:"STARRED/OTHER";
                else if(ContextOrdinary.Contains(name))frame.PrefixRole="PREFIX/"+name;
            }
            string role=null;
            if(digest==residualDigest)role="PRIOR_RESIDUAL_CONTROL_1";
            else
            {
                switch(name)
                {
                    case "v":role="HIDDEN_CONTROL";break;
                    case "field":role="FIELD";break;
                    case "fldinst":role="FIELD_INSTRUCTION";break;
                    case "fldrslt":role="FIELD_RESULT";break;
                    case "datafield":role="FIELD_DATA";break;
                }
            }
            if(role==null)return;
            Need(targets.Count<ContextTargetLimit,"CONTEXT_TARGET_CAP");
            var ids=new int[depth];var digests=new string[depth];
            for(int i=0;i<depth;i++)
            {
                Need(frames[i]!=null,"CONTEXT_FRAME");
                ids[i]=frames[i].Id;digests[i]=frames[i].PrefixDigest;
            }
            targets.Add(new ContextTarget{Role=role,Token=token,Frame=frame,
                AncestorIds=ids,AncestorPrefixDigests=digests});
        }
        public void Token(int depth,int kind,int extent,bool unicode)
        {
            if(depth==0){Need(kind==3,"CONTEXT_TAIL");tailTokens++;return;}
            ContextFrame frame=frames[depth-1];
            Need(frame!=null,"CONTEXT_FRAME");
            frame.Direct.Token(kind,extent,unicode);
        }
        public void Close(int depth,int token)
        {
            ContextFrame frame=frames[depth-1];
            Need(frame!=null && frame.Start<token && frame.End==0,"CONTEXT_FRAME");
            frame.End=token;frame.Subtree.Add(frame.Direct);closedGroups++;
            if(frame.Starred)starredGroups++;
            if(frame.PrefixRole!=null)
            {
                ContextAggregate got;
                if(!aggregates.TryGetValue(frame.PrefixRole,out got))
                {
                    Need(aggregates.Count<ContextStarred.Count+ContextOrdinary.Count+1,"CONTEXT_PREFIX_CAP");
                    got=new ContextAggregate();aggregates.Add(frame.PrefixRole,got);
                }
                got.Add(frame);
            }
            if(depth==1){Need(root==null,"CONTEXT_ROOT");root=frame;}
            else
            {
                Need(frames[depth-2]!=null,"CONTEXT_FRAME");
                frames[depth-2].Subtree.Add(frame.Subtree);
            }
            frames[depth-1]=null;
        }
        public System.Collections.Generic.Dictionary<string,object> Finish(int tokens,int groups,int starred)
        {
            Need(root!=null && closedGroups==groups && starredGroups==starred &&
                root.Subtree.Values[0]+tailTokens==tokens,"CONTEXT_COMPLETE_PARTITION");
            var targetRows=new System.Collections.Generic.List<object>();
            int last=0;
            foreach(ContextTarget target in targets)
            {
                ContextFrame frame=target.Frame;
                Need(target.Token>last && frame.Start<target.Token && target.Token<frame.End &&
                    target.AncestorIds.Length==target.AncestorPrefixDigests.Length &&
                    target.AncestorIds.Length>=1 && target.AncestorIds.Length<=ContextDepthLimit &&
                    target.AncestorIds[target.AncestorIds.Length-1]==frame.Id,"CONTEXT_TARGET_JOIN");
                last=target.Token;
                targetRows.Add(new System.Collections.Generic.Dictionary<string,object>{
                    {"role",target.Role},{"token",target.Token},{"group",frame.Id},
                    {"groupStart",frame.Start},{"groupEnd",frame.End},
                    {"ancestorGroups",target.AncestorIds},
                    {"ancestorPrefixDigests",target.AncestorPrefixDigests},
                    {"direct",frame.Direct.Copy()},{"subtree",frame.Subtree.Copy()}
                });
            }
            var keys=new string[aggregates.Count];aggregates.Keys.CopyTo(keys,0);
            System.Array.Sort(keys,System.StringComparer.Ordinal);
            var prefixRows=new System.Collections.Generic.List<object>();
            foreach(string key in keys)
            {
                ContextAggregate got=aggregates[key];
                prefixRows.Add(new System.Collections.Generic.Dictionary<string,object>{
                    {"role",key},{"groups",got.Groups},{"direct",got.Direct.Copy()},
                    {"subtree",got.Subtree.Copy()}
                });
            }
            return new System.Collections.Generic.Dictionary<string,object>{
                {"profile","COMPLETE_LEXICAL_CONTEXT_ONLY"},
                {"columns",new string[]{"tokens","rawTextTokens","rawTextBytes","hexTokens",
                    "unicodeControlTokens","controlSymbolTokens","binaryBytes"}},
                {"groups",closedGroups},{"starredGroups",starredGroups},{"rootTokens",root.Subtree.Values[0]},
                {"tailTokens",tailTokens},{"targetRows",targetRows.ToArray()},{"prefixRows",prefixRows.ToArray()},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        }
    }

    private sealed class Engine : System.IDisposable
    {
        private readonly byte[] body;
        private readonly int depthCap,tokenCap,distinctCap;
        private readonly byte[] groupState;
        private readonly ContextScope context;
        private readonly System.Collections.Generic.Dictionary<string,Control> controls =
            new System.Collections.Generic.Dictionary<string,Control>(System.StringComparer.Ordinal);
        private readonly System.Collections.Generic.Dictionary<string,Parameter> parameters =
            new System.Collections.Generic.Dictionary<string,Parameter>(System.StringComparer.Ordinal);
        private readonly System.Security.Cryptography.IncrementalHash shape =
            System.Security.Cryptography.IncrementalHash.CreateHash(
                System.Security.Cryptography.HashAlgorithmName.SHA256);
        private readonly byte[] record = new byte[48];

        private int cursor,covered,tokens,depth,maxDepth,groups,layoutBytes,textBytes,highBytes,
            hexEscapes,symbols,unknownSymbols,starredGroups,binaryBytes,binaryControls;
        private bool rootClosed,headerSeen;

        public Engine(byte[] bytes,int depthLimit,int tokenLimit,int distinctLimit,ContextScope scope=null)
        {
            body=bytes; depthCap=depthLimit; tokenCap=tokenLimit; distinctCap=distinctLimit;
            groupState=new byte[depthCap];context=scope;
        }
        public void Dispose() { shape.Dispose(); }

        private void Store32(int offset,int value)
        {
            for(int i=0;i<4;i++) record[offset+i]=(byte)((value>>(8*i))&255);
        }
        private void Emit(int kind,int flags,int begin,int end,int aux,string wordDigest,bool unicodeWord=false)
        {
            Need(begin==covered && end>begin && end<=body.Length,"COMPLETE_TOKEN_EXTENT");
            Need(tokens<tokenCap,"TOKEN_CAP");
            System.Array.Clear(record,0,record.Length);
            record[0]=(byte)kind; record[1]=(byte)flags;
            record[2]=(byte)(depth&255); record[3]=(byte)(depth>>8);
            Store32(4,end-begin); Store32(8,aux);
            if(wordDigest!=null)
            {
                byte[] digest=System.Convert.FromHexString(wordDigest);
                Need(digest.Length==32,"WORD_DIGEST");
                System.Array.Copy(digest,0,record,12,32);
            }
            shape.AppendData(record);
            if(context!=null)context.Token(depth,kind,end-begin,unicodeWord);
            tokens++; covered=end;
        }
        private void EndGroupPrefix()
        {
            Need(depth>0,"GROUP_SCOPE");
            Need(groupState[depth-1]!=2,"STAR_REQUIRES_CONTROL_WORD");
            groupState[depth-1]=1;
        }
        private void OpenGroup()
        {
            int begin=cursor++;
            Need(!rootClosed && depth<depthCap,"GROUP_DEPTH_OR_ROOT");
            if(depth>0) EndGroupPrefix();
            groupState[depth]=0; depth++; groups++;
            if(depth>maxDepth) maxDepth=depth;
            if(context!=null)context.Open(depth,groups,tokens+1);
            Emit(1,0,begin,cursor,0,null);
        }
        private void CloseGroup()
        {
            int begin=cursor++;
            Need(depth>0 && headerSeen,"UNBALANCED_GROUP");
            Need(groupState[depth-1]!=2,"STAR_REQUIRES_CONTROL_WORD");
            Emit(2,0,begin,cursor,0,null);
            if(context!=null)context.Close(depth,tokens);
            depth--;
            if(depth==0) rootClosed=true;
        }
        private void ReadLayout()
        {
            int begin=cursor;
            while(cursor<body.Length && Layout(body[cursor]))cursor++;
            layoutBytes+=cursor-begin;
            Emit(3,0,begin,cursor,0,null);
        }
        private void ReadTail()
        {
            int begin=cursor;
            while(cursor<body.Length && Tail(body[cursor]))cursor++;
            Need(cursor==body.Length && cursor>begin,"TRAILING_ROOT_DATA");
            layoutBytes+=cursor-begin;
            Emit(3,0,begin,cursor,0,null);
        }
        private void TrackWord(string name,bool first,bool starred,bool hasParameter,int parameter)
        {
            Control row;
            if(!controls.TryGetValue(name,out row))
            {
                Need(controls.Count<distinctCap,"DISTINCT_CONTROL_CAP");
                row=new Control{
                    Name=name,Digest=Digest(System.Text.Encoding.ASCII.GetBytes(name)),First=tokens+1
                };
                controls.Add(name,row);
            }
            row.Count++;
            if(first)row.GroupStarts++;
            if(starred)row.Starred++;
            if(hasParameter)row.Parameters++;
            if(hasParameter && (name=="ansicpg" || name=="cpg" || name=="fcharset" || name=="uc"))
            {
                string key=name+":"+parameter.ToString(System.Globalization.CultureInfo.InvariantCulture);
                Parameter p;
                if(!parameters.TryGetValue(key,out p))
                {
                    Need(parameters.Count<ParameterLimit,"PARAMETER_PROFILE_CAP");
                    p=new Parameter{Name=name,Value=parameter};parameters.Add(key,p);
                }
                p.Count++;
            }
        }
        private void ReadWord(int begin)
        {
            int wordStart=cursor;
            while(cursor<body.Length && Letter(body[cursor]))
            {
                cursor++;
                Need(cursor-wordStart<=32,"CONTROL_WORD_LENGTH");
            }
            string name=System.Text.Encoding.ASCII.GetString(body,wordStart,cursor-wordStart);
            int digitStart=cursor;
            bool negative=cursor<body.Length && body[cursor]==45;
            if(negative){cursor++;digitStart=cursor;Need(cursor<body.Length && Digit(body[cursor]),"SIGNED_PARAMETER");}
            long magnitude=0;
            while(cursor<body.Length && Digit(body[cursor]))
            {
                magnitude=magnitude*10+body[cursor]-48;
                cursor++;
                Need(cursor-digitStart<=10 && magnitude<=(negative?2147483648L:2147483647L),"PARAMETER_RANGE");
            }
            bool hasParameter=cursor>digitStart;
            int value=hasParameter?(int)(negative?-magnitude:magnitude):0;
            int digits=cursor-digitStart;
            bool space=cursor<body.Length && body[cursor]==32;
            if(space)cursor++;
            bool first=groupState[depth-1]!=1;
            bool starred=groupState[depth-1]==2;
            if(!headerSeen)
            {
                Need(depth==1 && begin==1 && name=="rtf" && hasParameter && !negative && digits==1 &&
                    value==1 && !starred,"EXACT_RTF_HEADER");
                headerSeen=true;
            }
            else Need(name!="rtf","DUPLICATE_RTF_HEADER");
            groupState[depth-1]=1;
            TrackWord(name,first,starred,hasParameter,value);
            int flags=(hasParameter?1:0)|(negative?2:0)|(space?4:0)|(starred?8:0);
            if(context!=null)context.Word(depth,tokens+1,name,controls[name].Digest,first,starred);
            Emit(4,flags,begin,cursor,0,controls[name].Digest,name=="u");
            if(name=="bin")
            {
                Need(hasParameter && !negative && space && value>=0 && value<=body.Length-cursor,
                    "BINARY_DELIMITER_OR_EXTENT");
                binaryControls++;
                if(value>0)
                {
                    int from=cursor;cursor+=value;binaryBytes+=value;
                    Emit(8,0,from,cursor,value,null);
                }
            }
        }
        private void ReadSlash()
        {
            int begin=cursor++;
            Need(depth>0 && cursor<body.Length,"TRUNCATED_ESCAPE");
            if(Letter(body[cursor])){ReadWord(begin);return;}
            Need(headerSeen,"EXACT_RTF_HEADER");
            byte b=body[cursor++];
            if(b==42)
            {
                Need(groupState[depth-1]==0 && depth>1,"STAR_POSITION");
                groupState[depth-1]=2;starredGroups++;
                Emit(5,1,begin,cursor,0,null);return;
            }
            EndGroupPrefix();
            if(b==39)
            {
                Need(cursor+2<=body.Length && Hex(body[cursor]) && Hex(body[cursor+1]),"HEX_ESCAPE");
                cursor+=2;hexEscapes++;
                Emit(6,0,begin,cursor,0,null);return;
            }
            if(Layout(b))
            {
                if(b==13 && cursor<body.Length && body[cursor]==10)cursor++;
                symbols++;Emit(5,2,begin,cursor,0,null);return;
            }
            Need(b>=32 && b<=126,"CONTROL_SYMBOL");
            symbols++;
            bool known=b==92 || b==123 || b==125 || b==126 || b==45 || b==95 || b==58 || b==124;
            if(!known)unknownSymbols++;
            // Shape deliberately never exports the escaped character or a Unicode/hex value.
            Emit(5,known?0:4,begin,cursor,0,null);
        }
        private void ReadText()
        {
            Need(headerSeen && depth>0,"EXACT_RTF_HEADER");
            EndGroupPrefix();
            int begin=cursor;
            while(cursor<body.Length)
            {
                byte b=body[cursor];
                if(b==92 || b==123 || b==125 || Layout(b))break;
                Need((b>=32 && b!=127) || b==9,"RAW_CONTROL_BYTE");
                if(b>=128)highBytes++;
                cursor++;
            }
            textBytes+=cursor-begin;
            Emit(7,0,begin,cursor,0,null);
        }

        public System.Collections.Generic.Dictionary<string,object> Run()
        {
            Need(body!=null && body.Length>=7 && body.Length<=BodyLimit,"BODY_EXTENT");
            Need(body[0]==123 && body[1]==92,"EXACT_RTF_HEADER");
            while(cursor<body.Length)
            {
                if(rootClosed){ReadTail();continue;}
                byte b=body[cursor];
                if(b==123)OpenGroup();
                else if(b==125)CloseGroup();
                else if(b==92)ReadSlash();
                else if(Layout(b)){Need(headerSeen,"EXACT_RTF_HEADER");ReadLayout();}
                else ReadText();
            }
            Need(headerSeen && rootClosed && depth==0 && covered==body.Length,"COMPLETE_ROOT_EXTENT");
            var names=new string[controls.Count];controls.Keys.CopyTo(names,0);
            System.Array.Sort(names,System.StringComparer.Ordinal);
            var rows=new System.Collections.Generic.List<object>();
            int unknown=0;
            foreach(string name in names)
            {
                var r=controls[name];bool known=Known.Contains(name);
                if(!known)unknown++;
                rows.Add(new System.Collections.Generic.Dictionary<string,object>{
                    {"known",known},{"control",known?name:null},{"nameSha256",r.Digest},{"count",r.Count},
                    {"firstToken",r.First},{"groupStarts",r.GroupStarts},{"starredGroupStarts",r.Starred},
                    {"parameterCount",r.Parameters},{"knownDestination",Destinations.Contains(name)}
                });
            }
            var keys=new string[parameters.Count];parameters.Keys.CopyTo(keys,0);
            System.Array.Sort(keys,System.StringComparer.Ordinal);
            var paramRows=new System.Collections.Generic.List<object>();
            foreach(string key in keys)
            {
                var p=parameters[key];
                paramRows.Add(new System.Collections.Generic.Dictionary<string,object>{
                    {"control",p.Name},{"value",p.Value},{"count",p.Count}
                });
            }
            var result=new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",true},{"predicate","NONE"},{"extentScope","COMPLETE_LEXICAL_ONLY"},
                {"inputBytes",body.Length},{"coveredBytes",covered},{"cursorBytes",cursor},
                {"tokens",tokens},{"groups",groups},{"maxDepth",maxDepth},{"layoutBytes",layoutBytes},
                {"textBytes",textBytes},{"rawHighBytes",highBytes},{"hexEscapes",hexEscapes},
                {"controlSymbols",symbols},{"unknownControlSymbols",unknownSymbols},
                {"starredGroups",starredGroups},{"binaryBytes",binaryBytes},{"binaryControls",binaryControls},
                {"distinctControls",controls.Count},{"unknownControls",unknown},
                {"shapeSchema","FLITZ_RTF_LEXICAL_SHAPE_R1"},
                {"shapeSha256",System.Convert.ToHexString(shape.GetHashAndReset())},
                {"controlRows",rows.ToArray()},{"parameterRows",paramRows.ToArray()},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
            if(context!=null)result.Add("context",context.Finish(tokens,groups,starredGroups));
            return result;
        }
        public System.Collections.Generic.Dictionary<string,object> Failure(string predicate)
        {
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"predicate",predicate},{"extentScope","UNASSESSED_PREFIX"},
                {"inputBytes",body==null?0:body.Length},{"coveredBytes",covered},
                {"cursorBytes",cursor},{"tokens",tokens},{"groups",groups},{"maxDepth",maxDepth},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        }
    }

    public static System.Collections.Generic.Dictionary<string,object> Scan(
        byte[] body,int depthCap,int tokenCap,int distinctCap)
    {
        if(depthCap<1 || depthCap>DepthLimit || tokenCap<1 || tokenCap>TokenLimit ||
            distinctCap<1 || distinctCap>DistinctLimit)
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"predicate","FIXED_CAPS"},{"extentScope","UNASSESSED"},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        using(var engine=new Engine(body,depthCap,tokenCap,distinctCap))
        {
            try{return engine.Run();}
            catch(Hold failure){return engine.Failure(failure.Predicate);}
            catch(System.Exception){return engine.Failure("INTERNAL_HOLD");}
        }
    }


    private static System.Collections.Generic.Dictionary<string,object> ScanContextCore(
        byte[] body,int depthCap,int tokenCap,int distinctCap,string residualDigest)
    {
        if(depthCap<1 || depthCap>DepthLimit || tokenCap<1 || tokenCap>TokenLimit ||
            distinctCap<1 || distinctCap>DistinctLimit)
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"predicate","FIXED_CAPS"},{"extentScope","UNASSESSED"},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        using(var engine=new Engine(body,depthCap,tokenCap,distinctCap,new ContextScope(residualDigest)))
        {
            try{return engine.Run();}
            catch(Hold failure){return engine.Failure(failure.Predicate);}
            catch(System.Exception){return engine.Failure("INTERNAL_HOLD");}
        }
    }
    public static System.Collections.Generic.Dictionary<string,object> ScanContext(
        byte[] body,int depthCap,int tokenCap,int distinctCap)
    {
        return ScanContextCore(body,depthCap,tokenCap,distinctCap,ResidualControlDigest);
    }

    private static byte[] Ascii(string text) { return System.Text.Encoding.ASCII.GetBytes(text); }
    private static byte[] Join(byte[] left,byte[] middle,byte[] right)
    {
        byte[] all=new byte[left.Length+middle.Length+right.Length];
        System.Array.Copy(left,0,all,0,left.Length);
        System.Array.Copy(middle,0,all,left.Length,middle.Length);
        System.Array.Copy(right,0,all,left.Length+middle.Length,right.Length);
        return all;
    }
    private static byte[] DeepFixture(int inner)
    {
        return Ascii("{\\rtf1"+new string('{',inner)+new string('}',inner)+"}");
    }
    private static byte[] DistinctFixture(int additional)
    {
        var b=new System.Text.StringBuilder("{\\rtf1");
        for(int i=0;i<additional;i++)
        {
            b.Append("\\zz");b.Append((char)('a'+i/26));b.Append((char)('a'+i%26));b.Append(' ');
        }
        b.Append('}');
        return Ascii(b.ToString());
    }
    private static byte[] ParameterFixture(int count)
    {
        var b=new System.Text.StringBuilder("{\\rtf1");
        for(int i=0;i<count;i++)
        {
            b.Append("\\uc");b.Append(i.ToString(System.Globalization.CultureInfo.InvariantCulture));b.Append(' ');
        }
        b.Append('}');
        return Ascii(b.ToString());
    }
    private static byte[] BodyFixture(int size)
    {
        return Ascii("{\\rtf1 "+new string('a',size-8)+"}");
    }

    private static System.Collections.Generic.Dictionary<string,object> ContextOf(
        System.Collections.Generic.Dictionary<string,object> got)
    {
        Need((bool)got["accepted"] && (string)got["extentScope"]=="COMPLETE_LEXICAL_ONLY" &&
            got.ContainsKey("context"),"CONTEXT_SYNTHETIC_POSITIVE");
        var context=(System.Collections.Generic.Dictionary<string,object>)got["context"];
        Need(context.Count==10 && (string)context["profile"]=="COMPLETE_LEXICAL_CONTEXT_ONLY" &&
            (string)context["textInterpretation"]=="UNASSESSED" &&
            (string)context["governingTerms"]=="UNASSESSED","CONTEXT_SYNTHETIC_SCOPE");
        return context;
    }
    private static System.Collections.Generic.Dictionary<string,object> Row(object row)
    {
        return (System.Collections.Generic.Dictionary<string,object>)row;
    }
    private static System.Collections.Generic.Dictionary<string,object> Prefix(
        System.Collections.Generic.Dictionary<string,object> context,string role)
    {
        foreach(object item in (object[])context["prefixRows"])
        {
            var row=Row(item);
            if((string)row["role"]==role)return row;
        }
        throw new Hold("CONTEXT_SYNTHETIC_PREFIX");
    }
    private static bool EqualInts(int[] left,int[] right)
    {
        if(left.Length!=right.Length)return false;
        for(int i=0;i<left.Length;i++)if(left[i]!=right[i])return false;
        return true;
    }
    private static void ContextBad(byte[] body,string predicate)
    {
        var got=ScanContext(body,DepthLimit,TokenLimit,DistinctLimit);
        Need(!(bool)got["accepted"] && (string)got["predicate"]==predicate &&
            !got.ContainsKey("context") && !got.ContainsKey("controlRows") &&
            !got.ContainsKey("shapeSha256"),"CONTEXT_SYNTHETIC_NEGATIVE");
    }
    private static byte[] TargetFixture(int count)
    {
        var b=new System.Text.StringBuilder("{\\rtf1");
        for(int i=0;i<count;i++)b.Append("\\v ");
        b.Append('}');
        return Ascii(b.ToString());
    }
    public static System.Collections.Generic.Dictionary<string,object> RunContextControls()
    {
        int positive=0,negative=0;
        try
        {
            var body=Ascii("{\\rtf1}");
            var ordinary=Scan(body,DepthLimit,TokenLimit,DistinctLimit);
            var observed=ScanContext(body,DepthLimit,TokenLimit,DistinctLimit);
            var context=ContextOf(observed);
            Need(!ordinary.ContainsKey("context") &&
                (string)ordinary["shapeSha256"]==(string)observed["shapeSha256"] &&
                (int)context["rootTokens"]==3 && (int)context["groups"]==1 &&
                ((object[])context["targetRows"]).Length==0,"CONTEXT_SYNTHETIC_LEXICAL_PARITY");
            positive++;

            body=Ascii("{\\rtf1{\\field{\\*\\fldinst X}{\\fldrslt \\u945?\\'e9\\~}{\\*\\datafield Y}}"+
                "{\\b \\v hidden}{\\listtext A}}");
            context=ContextOf(ScanContext(body,DepthLimit,TokenLimit,DistinctLimit));
            var rows=(object[])context["targetRows"];
            string[] roles={"FIELD","FIELD_INSTRUCTION","FIELD_RESULT","FIELD_DATA","HIDDEN_CONTROL"};
            int[] tokens={4,7,11,19,25};int[] starts={3,5,10,17,23};int[] ends={22,9,16,21,27};
            Need((int)context["groups"]==7 && (int)context["starredGroups"]==2 &&
                (int)context["rootTokens"]==32 && rows.Length==5,"CONTEXT_SYNTHETIC_FIELD_COUNT");
            for(int i=0;i<roles.Length;i++)
            {
                var row=Row(rows[i]);
                Need(row.Count==9 && (string)row["role"]==roles[i] && (int)row["token"]==tokens[i] &&
                    (int)row["group"]==i+2 && (int)row["groupStart"]==starts[i] &&
                    (int)row["groupEnd"]==ends[i],"CONTEXT_SYNTHETIC_FIELD_JOIN");
            }
            Need(EqualInts((int[])Row(rows[0])["direct"],new int[]{3,0,0,0,0,0,0}) &&
                EqualInts((int[])Row(rows[0])["subtree"],new int[]{20,3,3,1,1,3,0}) &&
                EqualInts((int[])Row(rows[2])["direct"],new int[]{7,1,1,1,1,1,0}) &&
                EqualInts((int[])Row(rows[4])["ancestorGroups"],new int[]{1,6}) &&
                ((string[])Row(rows[4])["ancestorPrefixDigests"])[1]==Digest(Ascii("b")) &&
                (int)Prefix(context,"STARRED/fldinst")["groups"]==1 &&
                (int)Prefix(context,"STARRED/datafield")["groups"]==1,"CONTEXT_SYNTHETIC_FIELD_SCOPE");
            positive++;

            body=Ascii("{\\rtf1{\\b \\FlitzUnknown9 x}{\\*\\FlitzUnknown y}}");
            context=ContextOf(ScanContextCore(body,DepthLimit,TokenLimit,DistinctLimit,Digest(Ascii("FlitzUnknown"))));
            rows=(object[])context["targetRows"];
            Need(rows.Length==2 && (string)Row(rows[0])["role"]=="PRIOR_RESIDUAL_CONTROL_1" &&
                (string)Row(rows[1])["role"]=="PRIOR_RESIDUAL_CONTROL_1" &&
                (int)Row(rows[0])["token"]==5 && (int)Row(rows[1])["token"]==10 &&
                ((string[])Row(rows[0])["ancestorPrefixDigests"])[1]==Digest(Ascii("b")) &&
                ((string[])Row(rows[1])["ancestorPrefixDigests"])[1]==Digest(Ascii("FlitzUnknown")) &&
                (int)Prefix(context,"STARRED/OTHER")["groups"]==1,"CONTEXT_SYNTHETIC_RESIDUAL");
            positive++;

            body=Ascii("{\\rtf1{\\*\\listtable{\\listlevel{\\leveltext X}{\\levelnumbers Y}}}{\\listtext Z}}");
            context=ContextOf(ScanContext(body,DepthLimit,TokenLimit,DistinctLimit));
            Need((int)context["rootTokens"]==22 && (int)context["starredGroups"]==1 &&
                EqualInts((int[])Prefix(context,"STARRED/listtable")["subtree"],new int[]{15,2,2,0,0,1,0}) &&
                EqualInts((int[])Prefix(context,"PREFIX/listlevel")["subtree"],new int[]{11,2,2,0,0,0,0}) &&
                (int)Prefix(context,"PREFIX/leveltext")["groups"]==1 &&
                (int)Prefix(context,"PREFIX/levelnumbers")["groups"]==1 &&
                (int)Prefix(context,"PREFIX/listtext")["groups"]==1,"CONTEXT_SYNTHETIC_LIST_SCOPE");
            positive++;

            context=ContextOf(ScanContext(Ascii("{\\rtf1}\r\n \t"),DepthLimit,TokenLimit,DistinctLimit));
            Need((int)context["rootTokens"]==3 && (int)context["tailTokens"]==1,"CONTEXT_SYNTHETIC_TAIL");
            positive++;
            context=ContextOf(ScanContext(TargetFixture(64),DepthLimit,TokenLimit,DistinctLimit));
            rows=(object[])context["targetRows"];
            Need(rows.Length==64 && (int)Row(rows[0])["token"]==3 && (int)Row(rows[63])["token"]==66 &&
                (int)context["rootTokens"]==67,"CONTEXT_SYNTHETIC_TARGET_CAP");
            positive++;
            context=ContextOf(ScanContext(DeepFixture(7),DepthLimit,TokenLimit,DistinctLimit));
            Need((int)context["groups"]==8 && (int)context["rootTokens"]==17,"CONTEXT_SYNTHETIC_DEPTH_CAP");
            positive++;

            ContextBad(TargetFixture(65),"CONTEXT_TARGET_CAP");negative++;
            ContextBad(DeepFixture(8),"CONTEXT_DEPTH_CAP");negative++;
            ContextBad(Ascii("{\\rtf1 "),"COMPLETE_ROOT_EXTENT");negative++;
            Need(positive==7 && negative==3,"CONTEXT_SYNTHETIC_TOTAL");
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",true},{"positive",positive},{"negative",negative},{"total",positive+negative},
                {"predicate","NONE"},{"actualVendorBytesUsed",false}
            };
        }
        catch(Hold failure)
        {
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"positive",positive},{"negative",negative},{"total",positive+negative},
                {"predicate",failure.Predicate},{"actualVendorBytesUsed",false}
            };
        }
        catch(System.Exception)
        {
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"positive",positive},{"negative",negative},{"total",positive+negative},
                {"predicate","INTERNAL_HOLD"},{"actualVendorBytesUsed",false}
            };
        }
    }

    private sealed class Controls
    {
        public int Positive,Negative,Ordinal;
        public System.Collections.Generic.Dictionary<string,object> Good(
            byte[] body,int depth=DepthLimit,int tokens=TokenLimit,int distinct=DistinctLimit)
        {
            Ordinal++;
            var got=Scan(body,depth,tokens,distinct);
            Need((bool)got["accepted"] && (string)got["extentScope"]=="COMPLETE_LEXICAL_ONLY" &&
                (int)got["inputBytes"]==body.Length && (int)got["coveredBytes"]==body.Length &&
                (int)got["cursorBytes"]==body.Length && (string)got["textInterpretation"]=="UNASSESSED" &&
                (string)got["governingTerms"]=="UNASSESSED","SYNTHETIC_POSITIVE");
            Positive++;
            return got;
        }
        public void Bad(byte[] body,string predicate,int depth=DepthLimit,int tokens=TokenLimit,
            int distinct=DistinctLimit)
        {
            Ordinal++;
            var got=Scan(body,depth,tokens,distinct);
            Need(!(bool)got["accepted"] && (string)got["predicate"]==predicate &&
                (string)got["extentScope"]=="UNASSESSED_PREFIX" && !got.ContainsKey("shapeSha256") &&
                !got.ContainsKey("controlRows") && !got.ContainsKey("parameterRows") &&
                (string)got["textInterpretation"]=="UNASSESSED" && (string)got["governingTerms"]=="UNASSESSED",
                "SYNTHETIC_NEGATIVE");
            Negative++;
        }
    }

    public static System.Collections.Generic.Dictionary<string,object> RunControls()
    {
        var c=new Controls();
        try
        {
            var r=c.Good(Ascii("{\\rtf1}"));
            Need((int)r["tokens"]==3 && (int)r["groups"]==1 &&
                (string)r["shapeSha256"]=="A42C4F967C5ED33B91776086AD62EB1460EC275F05036F536752808D439F2CA2",
                "SYNTHETIC_SHAPE");
            r=c.Good(Ascii("{\\rtf1\\ansi\\ansicpg1252\\uc1\\u945?{\\*\\Foo hidden}\\par}"));
            Need((int)r["unknownControls"]==1 && (int)r["starredGroups"]==1 &&
                ((object[])r["parameterRows"]).Length==2,"SYNTHETIC_DESTINATION");
            var unknownSeen=false;
            foreach(object item in (object[])r["controlRows"])
            {
                var row=(System.Collections.Generic.Dictionary<string,object>)item;
                if(!(bool)row["known"])
                {
                    Need(!unknownSeen && row["control"]==null &&
                        (string)row["nameSha256"]==Digest(Ascii("Foo")) &&
                        (int)row["starredGroupStarts"]==1,"SYNTHETIC_UNKNOWN_HASH");
                    unknownSeen=true;
                }
            }
            Need(unknownSeen,"SYNTHETIC_UNKNOWN_HASH");
            r=c.Good(Ascii("{\\rtf1 escaped\\{\\}\\\\\\'e9\\~\\-\\_\\\r\n}"));
            Need((int)r["hexEscapes"]==1 && (int)r["controlSymbols"]==7,"SYNTHETIC_ESCAPES");
            r=c.Good(Join(Ascii("{\\rtf1\\bin4 "),new byte[]{0,123,125,255},Ascii("}")));
            Need((int)r["binaryBytes"]==4 && (int)r["binaryControls"]==1 &&
                (int)r["rawHighBytes"]==0,"SYNTHETIC_BINARY");
            r=c.Good(Ascii("{\\rtf1\\Foo \\foo }"));
            Need((int)r["unknownControls"]==2,"SYNTHETIC_CASE");
            c.Good(Ascii("{\\rtf1\\"+new string('a',32)+" }"));
            c.Good(Ascii("{\\rtf1\\x2147483647 \\y-2147483648 }"));
            r=c.Good(DeepFixture(127));
            Need((int)r["maxDepth"]==128,"SYNTHETIC_DEPTH");
            r=c.Good(Ascii("{\\rtf1 a}"),DepthLimit,4);
            Need((int)r["tokens"]==4,"SYNTHETIC_TOKEN_CAP");
            r=c.Good(DistinctFixture(511));
            Need((int)r["distinctControls"]==512,"SYNTHETIC_DISTINCT");
            r=c.Good(Ascii("{\\rtf1\r\n{}x}\r\n \t"));
            Need((int)r["layoutBytes"]==6,"SYNTHETIC_LAYOUT");
            r=c.Good(Ascii("{\\rtf1\\bin0 }"));
            Need((int)r["binaryBytes"]==0 && (int)r["binaryControls"]==1,"SYNTHETIC_ZERO_BINARY");
            r=c.Good(ParameterFixture(128));
            Need(((object[])r["parameterRows"]).Length==128,"SYNTHETIC_PARAMETER_CAP");
            r=c.Good(BodyFixture(BodyLimit));
            Need((int)r["inputBytes"]==BodyLimit,"SYNTHETIC_BODY_CAP");
            r=c.Good(Join(Ascii("{\\rtf1 "),new byte[]{233},Ascii("}")));
            Need((int)r["rawHighBytes"]==1,"SYNTHETIC_HIGH_BYTE");

            c.Bad(Ascii("{\\rtf01}"),"EXACT_RTF_HEADER");
            c.Bad(Ascii("{\\rtf2}"),"EXACT_RTF_HEADER");
            c.Bad(Ascii("x{\\rtf1}"),"EXACT_RTF_HEADER");
            c.Bad(Ascii("{\\rtf1{\\rtf1}}"),"DUPLICATE_RTF_HEADER");
            c.Bad(Ascii("{\\rtf1}{\\rtf1}"),"TRAILING_ROOT_DATA");
            c.Bad(Ascii("{\\rtf1 "),"COMPLETE_ROOT_EXTENT");
            c.Bad(Ascii("{\\rtf1\\*\\foo}"),"STAR_POSITION");
            c.Bad(Ascii("{\\rtf1{\\*}}"),"STAR_REQUIRES_CONTROL_WORD");
            c.Bad(Ascii("{\\rtf1\\"+new string('a',33)+" }"),"CONTROL_WORD_LENGTH");
            c.Bad(Ascii("{\\rtf1\\x00000000000 }"),"PARAMETER_RANGE");
            c.Bad(Ascii("{\\rtf1\\x2147483648 }"),"PARAMETER_RANGE");
            c.Bad(Ascii("{\\rtf1\\x- }"),"SIGNED_PARAMETER");
            c.Bad(Ascii("{\\rtf1\\'Q1}"),"HEX_ESCAPE");
            c.Bad(Ascii("{\\rtf1\\"),"TRUNCATED_ESCAPE");
            c.Bad(Ascii("{\\rtf1\\bin2AB}"),"BINARY_DELIMITER_OR_EXTENT");
            c.Bad(Ascii("{\\rtf1\\bin99 a}"),"BINARY_DELIMITER_OR_EXTENT");
            c.Bad(Join(Ascii("{\\rtf1 "),new byte[]{0},Ascii("}")),"RAW_CONTROL_BYTE");
            c.Bad(DeepFixture(128),"GROUP_DEPTH_OR_ROOT");
            c.Bad(Ascii("{\\rtf1 a}"),"TOKEN_CAP",DepthLimit,3);
            c.Bad(DistinctFixture(512),"DISTINCT_CONTROL_CAP");
            c.Bad(ParameterFixture(129),"PARAMETER_PROFILE_CAP");
            c.Bad(BodyFixture(BodyLimit+1),"BODY_EXTENT");
            c.Bad(Ascii("{\\rtf1}x"),"TRAILING_ROOT_DATA");
            Need(c.Positive==15 && c.Negative==23 && c.Ordinal==38,"SYNTHETIC_TOTAL");
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",true},{"positive",c.Positive},{"negative",c.Negative},{"total",c.Ordinal},
                {"predicate","NONE"},{"actualVendorBytesUsed",false}
            };
        }
        catch(Hold failure)
        {
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"positive",c.Positive},{"negative",c.Negative},{"total",c.Ordinal},
                {"predicate",failure.Predicate},{"actualVendorBytesUsed",false}
            };
        }
        catch(System.Exception)
        {
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"positive",c.Positive},{"negative",c.Negative},{"total",c.Ordinal},
                {"predicate","INTERNAL_HOLD"},{"actualVendorBytesUsed",false}
            };
        }
    }
}
'@
    $script:OriginalCompileAttempted=$true
    & $script:UtilityAddType -TypeDefinition $source -Language CSharp -ErrorAction Stop
    $script:OriginalCompileReturned=$true
    Assert-CensusPredicate ([Runtime.InteropServices.Marshal]::SizeOf(
        [type][FlitzMsixStockFileIdentity+FileInfo]) -eq 52)
    $script:OriginalHelperAdmitted=$true
}

function Get-HeldStamp([IO.FileStream]$Stream, [long]$Maximum) {
    $value = [FlitzMsixStockFileIdentity+FileInfo]::new()
    Assert-CensusPredicate ([FlitzMsixStockFileIdentity]::GetFileInformationByHandle(
        $Stream.SafeFileHandle,[ref]$value))
    $size = [uint64]$value.SizeHigh * 4294967296L + [uint64]$value.SizeLow
    Assert-CensusPredicate ($value.Links -eq 1 -and $size -gt 0 -and $size -le $Maximum -and $Stream.Length -eq $size)
    Assert-CensusPredicate (($value.Attributes -band 0x410) -eq 0)
    Assert-CensusPredicate ($value.IndexHigh -ne 0 -or $value.IndexLow -ne 0)
    return ('{0}:{1}:{2}:{3}:{4}:{5}:{6}:{7}:{8}:{9}' -f
        $value.Volume,$value.IndexHigh,$value.IndexLow,$size,$value.Links,$value.Attributes,
        $value.Creation.High,$value.Creation.Low,$value.Write.High,$value.Write.Low)
}

function Get-HeldHash([IO.FileStream]$Stream, [long]$Maximum, [string]$Mark) {
    Assert-CensusPredicate ((Get-HeldStamp $Stream $Maximum) -ceq $Mark)
    $length = $Stream.Length
    $Stream.Position = 0
    $digest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Stream))
    Assert-CensusPredicate ($Stream.Position -eq $length -and $Stream.ReadByte() -eq -1)
    Assert-CensusPredicate ((Get-HeldStamp $Stream $Maximum) -ceq $Mark)
    return $digest
}

function Assert-PathRepeat([string]$Path, [long]$Maximum, [string]$Mark) {
    Assert-ProtectedPath $Path $false
    $again = [IO.FileStream]::new($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try { Assert-CensusPredicate ((Get-HeldStamp $again $Maximum) -ceq $Mark) }
    finally { $again.Dispose() }
}

function Get-PeGeometry([IO.FileStream]$Stream) {
    Assert-CensusPredicate ($Stream.Length -ge 512)
    $dos = [byte[]]::new(64)
    $Stream.Position = 0
    $Stream.ReadExactly($dos,0,$dos.Length)
    Assert-CensusPredicate ($dos[0] -eq 0x4D -and $dos[1] -eq 0x5A)
    $offset = [BitConverter]::ToUInt32($dos,60)
    Assert-CensusPredicate ($offset -ge 64 -and $offset -le 1048576 -and $offset + 26 -le $Stream.Length)
    $Stream.Position = $offset
    $header = [byte[]]::new(26)
    $Stream.ReadExactly($header,0,$header.Length)
    Assert-CensusPredicate ([BitConverter]::ToUInt32($header,0) -eq 0x4550)
    $machine = [BitConverter]::ToUInt16($header,4)
    $sections = [BitConverter]::ToUInt16($header,6)
    $optional = [BitConverter]::ToUInt16($header,20)
    $character = [BitConverter]::ToUInt16($header,22)
    Assert-CensusPredicate ($machine -eq 0x8664 -and $sections -ge 1 -and $sections -le 96 -and
        $optional -ge 112 -and $offset + 24 + $optional + 40 * $sections -le $Stream.Length -and
        [BitConverter]::ToUInt16($header,24) -eq 0x20B -and
        ($character -band 2) -ne 0 -and ($character -band 0x2000) -eq 0)
    return [ordered]@{ machine='AMD64'; pe='PE32_PLUS'; sections=$sections }
}

function Get-SdkRegistry {
    $roots = @()
    $bundles = @()
    $matchingNameCount = 0
    foreach ($view in @(
        [Microsoft.Win32.RegistryView]::Registry64,[Microsoft.Win32.RegistryView]::Registry32
    )) {
        $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,$view)
        try {
            $root = $base.OpenSubKey('SOFTWARE\Microsoft\Windows Kits\Installed Roots',$false)
            if ($null -ne $root) {
                try {
                    $value = $root.GetValue('KitsRoot10',$null,$RegistryLiteral)
                    if ($null -ne $value) {
                        Assert-CensusPredicate ($value -is [string] -and $value -cin @($Sdk,($Sdk + '\')))
                        $roots += $view.ToString()
                    }
                } finally { $root.Dispose() }
            }
            $uninstall = $base.OpenSubKey('SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',$false)
            if ($null -eq $uninstall) { continue }
            try {
                Assert-CensusPredicate ($uninstall.SubKeyCount -le 4096)
                $names = $uninstall.GetSubKeyNames()
                Assert-CensusPredicate ($names.Length -le 4096)
                foreach ($name in $names) {
                    $entry = $uninstall.OpenSubKey($name,$false)
                    if ($null -eq $entry) { continue }
                    try {
                        $display = $entry.GetValue('DisplayName',$null,$RegistryLiteral)
                        if ($display -isnot [string] -or
                            $display -cne 'Windows SDK') { continue }
                        $matchingNameCount++
                        $ver = $entry.GetValue('DisplayVersion',$null,$RegistryLiteral)
                        if ($ver -isnot [string] -or $ver -cne $SdkDisplay) { continue }
                        Assert-CensusPredicate ($name -cmatch $GuidName)
                        $publisher = $entry.GetValue('Publisher',$null,$RegistryLiteral)
                        Assert-CensusPredicate ($publisher -ceq 'Microsoft Corporation')
                        $cache = $entry.GetValue('BundleCachePath',$null,$RegistryLiteral)
                        $cacheState = if ($null -eq $cache) { 'ABSENT' }
                        elseif ($cache -is [string] -and $cache.Length -le 260 -and
                            $cache -cmatch $BundleCachePattern) {
                            'REGISTERED_BOUNDED_SHAPE_NOT_OPENED'
                        } else { 'OTHER_SHAPE_NOT_OPENED' }
                        $keySha = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
                            [Text.Encoding]::ASCII.GetBytes($name.ToUpperInvariant())))
                        $bundles += [ordered]@{
                            view=$view.ToString(); displayVersion=$ver; productKeySha256=$keySha;
                            publisher='Microsoft Corporation'; bundleCache=$cacheState
                        }
                        Assert-CensusPredicate ($bundles.Count -le 2)
                    } finally { $entry.Dispose() }
                }
            } finally { $uninstall.Dispose() }
        } finally { $base.Dispose() }
    }
    $script:RegistryCandidate = [ordered]@{
        rootViews=$roots; matchingNameCount=$matchingNameCount;
        exactBundleCount=$bundles.Count; cacheOpened=$false
    }
    Assert-CensusPredicate ($roots.Count -ge 1 -and $roots.Count -le 2 -and $bundles.Count -eq 1)
    return [ordered]@{
        rootViews=$roots; matchingNameCount=$matchingNameCount;
        exactBundleCount=1; bundle=$bundles[0]; cacheOpened=$false
    }
}

function Test-OptionalOrdinary([string]$Path,[bool]$Directory) {
    try { Assert-PlainPath $Path $Directory; return $true }
    catch [IO.FileNotFoundException] { return $false }
    catch [IO.DirectoryNotFoundException] { return $false }
}


function Assert-StockModulePath([string]$Path,[bool]$Directory) {
    Assert-CensusPredicate ([IO.Path]::IsPathFullyQualified($Path) -and [IO.Path]::GetFullPath($Path) -ceq $Path)
    Assert-CensusPredicate ($Path -ceq $StockPsRoot -or
        $Path.StartsWith($StockPsRoot+'\',[StringComparison]::Ordinal))
    $attrs=[IO.File]::GetAttributes($Path)
    Assert-CensusPredicate (($attrs -band [IO.FileAttributes]::ReparsePoint) -eq 0 -and
        ((($attrs -band [IO.FileAttributes]::Directory) -ne 0) -eq $Directory))
    Assert-ProtectedAcl $Path
    $d=[IO.Directory]::GetParent($Path)
    $depth=0
    while($null -ne $d){
        $depth++
        $attrs=[IO.File]::GetAttributes($d.FullName)
        Assert-CensusPredicate ($depth -le 16 -and ($attrs -band [IO.FileAttributes]::Directory) -ne 0 -and
            ($attrs -band [IO.FileAttributes]::ReparsePoint) -eq 0)
        if($d.FullName -ceq 'C:\Program Files' -or
            $d.FullName.StartsWith('C:\Program Files\',[StringComparison]::Ordinal)){
            Assert-ProtectedAcl $d.FullName
        }
        $d=$d.Parent
    }
}
function Get-StockModulePlainStamp([string]$Path,[long]$Maximum) {
    Assert-StockModulePath $Path $false
    $f=[IO.FileInfo]::new($Path)
    $f.Refresh()
    Assert-CensusPredicate ($f.Exists -and $f.Length -gt 0 -and $f.Length -le $Maximum)
    return ('{0}|{1}|{2}|{3}' -f $f.Length,$f.CreationTimeUtc.Ticks,$f.LastWriteTimeUtc.Ticks,[int]$f.Attributes)
}
function Get-StockModulePlainHash([IO.FileStream]$Stream,[long]$Extent) {
    Assert-CensusPredicate ($Stream.Length -eq $Extent)
    $Stream.Position=0
    $digest=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Stream))
    Assert-CensusPredicate ($Stream.Position -eq $Extent -and
        $Stream.ReadByte() -eq -1 -and $Stream.Length -eq $Extent)
    return $digest
}
function Open-StockModuleRole([string]$Role,[string]$Path,[long]$Maximum) {
    $mark=Get-StockModulePlainStamp $Path $Maximum
    $stream=[IO.FileStream]::new($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $extent=$stream.Length
        Assert-CensusPredicate ($extent -gt 0 -and $extent -le $Maximum)
        $digest=Get-StockModulePlainHash $stream $extent
        Assert-CensusPredicate ((Get-StockModulePlainStamp $Path $Maximum) -ceq $mark)
        $row=[ordered]@{
            role=$Role;bytes=$extent;sha256=$digest;plainRepeated=$false;identityRepeated=$false;
            priorExactHash='UNASSESSED';stockManagedModule=$true;fileVersion='UNASSESSED'
        }
        $held=[ordered]@{path=$Path;stream=$stream;maximum=$Maximum;plain=$mark;native=$null;row=$row}
        $script:ModuleHolds.Add($held)
        $script:ModuleRows.Add($row)
        return ,$held
    }catch{$stream.Dispose();throw}
}
function Confirm-StockModulePlain($Held) {
    Assert-CensusPredicate ((Get-StockModulePlainHash $Held.stream $Held.row.bytes) -ceq $Held.row.sha256 -and
        (Get-StockModulePlainStamp $Held.path $Held.maximum) -ceq $Held.plain)
    $again=[IO.FileStream]::new($Held.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{Assert-CensusPredicate ((Get-StockModulePlainHash $again $Held.row.bytes) -ceq $Held.row.sha256)}
    finally{$again.Dispose()}
    $Held.row.plainRepeated=$true
}
function Confirm-StockModuleNative($Held) {
    Assert-CensusPredicate ($null -ne $Held.native -and
        (Get-HeldHash $Held.stream $Held.maximum $Held.native) -ceq $Held.row.sha256)
    $again=[IO.FileStream]::new($Held.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{Assert-CensusPredicate ((Get-HeldStamp $again $Held.maximum) -ceq $Held.native)}
    finally{$again.Dispose()}
    $Held.row.identityRepeated=$true
}
function Get-FixedConstantTable([string]$Text,[int]$ExpectedKeys) {
    Assert-CensusPredicate ($ExpectedKeys -cin @(1,12) -and $Text.Length -gt 0 -and $Text.Length -le 65536)
    [System.Management.Automation.Language.Token[]]$tokens=$null
    [System.Management.Automation.Language.ParseError[]]$errors=$null
    $ast=[System.Management.Automation.Language.Parser]::ParseInput(
        $Text,'flitz-stock-utility-manifest.psd1',[ref]$tokens,[ref]$errors)
    Assert-CensusPredicate ($null -ne $ast -and $null -ne $tokens -and $null -ne $errors -and
        $errors.Length -eq 0 -and $tokens.Length -gt 0 -and $tokens.Length -le 4096 -and
        $ast.Attributes.Count -eq 0 -and
        $null -eq $ast.ParamBlock -and $null -eq $ast.DynamicParamBlock -and $null -eq $ast.BeginBlock -and
        $null -eq $ast.ProcessBlock -and $null -eq $ast.CleanBlock -and $ast.UsingStatements.Count -eq 0 -and
        $null -ne $ast.EndBlock -and $ast.EndBlock.Unnamed -and $ast.EndBlock.Statements.Count -eq 1 -and
        ($null -eq $ast.EndBlock.Traps -or $ast.EndBlock.Traps.Count -eq 0) -and
        $null -eq $ast.ScriptRequirements)
    $statement=$ast.EndBlock.Statements[0]
    Assert-CensusPredicate ($statement -is [System.Management.Automation.Language.PipelineAst] -and
        !$statement.Background -and $statement.PipelineElements.Count -eq 1 -and
        $statement.PipelineElements[0] -is [System.Management.Automation.Language.CommandExpressionAst] -and
        $statement.PipelineElements[0].Redirections.Count -eq 0)
    $expression=$statement.PipelineElements[0].Expression
    Assert-CensusPredicate ($expression -is [System.Management.Automation.Language.HashtableAst] -and
        $expression.KeyValuePairs.Count -eq $ExpectedKeys)
    # SafeGetValue also supports some nonliteral safe expressions. Admit only this closed literal AST first.
    $nodes=@($expression.FindAll({param($item) $null -ne $item},$true))
    Assert-CensusPredicate ($nodes.Count -gt 0 -and $nodes.Count -le 4096)
    foreach($node in $nodes){
        switch -CaseSensitive ($node.GetType().Name){
            'HashtableAst' {
                Assert-CensusPredicate ([object]::ReferenceEquals($node,$expression))
            }
            'StringConstantExpressionAst' {
                Assert-CensusPredicate ($node.Value -is [string] -and $node.Value.Length -le 128 -and
                    !$node.Value.Contains([char]0))
            }
            'ArrayExpressionAst' {
                Assert-CensusPredicate ($null -ne $node.SubExpression)
            }
            'ArrayLiteralAst' {
                Assert-CensusPredicate ($node.Elements.Count -gt 0 -and $node.Elements.Count -le 256)
            }
            'StatementBlockAst' {
                Assert-CensusPredicate ($node.Statements.Count -le 256 -and
                    ($null -eq $node.Traps -or $node.Traps.Count -eq 0))
            }
            'PipelineAst' {
                Assert-CensusPredicate (!$node.Background -and $node.PipelineElements.Count -eq 1)
            }
            'CommandExpressionAst' {
                Assert-CensusPredicate ($node.Redirections.Count -eq 0)
            }
            default { Assert-CensusPredicate $false }
        }
    }
    # The only constant construction happens after all AST nodes have been typed and bounded.
    $result=$expression.SafeGetValue()
    Assert-CensusPredicate ($result -is [Collections.Hashtable] -and $result.Count -eq $ExpectedKeys)
    return ,$result
}
function Test-ConstantManifestShape {
    $positive=Get-FixedConstantTable '@{Name=@("one","two")}' 1
    Assert-CensusPredicate ($positive.Name.Count -eq 2 -and $positive.Name[0] -ceq 'one' -and
        $positive.Name[1] -ceq 'two')
    $negative=@(
        '@{Name=$env:HOME}',
        '@{Name="$([string]42)"}',
        '@{Name=$(Get-Date)}',
        '@{Name=@{Inner="x"}}',
        '@{Name="x"} &',
        '@{Name="x"} > $null',
        ('param()'+[char]10+'@{Name="x"}'),
        ('#requires -Version 7.0'+[char]10+'@{Name="x"}')
    )
    $refusedCount=0
    foreach($fixture in $negative){
        [System.Management.Automation.Language.Token[]]$tokens=$null
        [System.Management.Automation.Language.ParseError[]]$errors=$null
        $ast=[System.Management.Automation.Language.Parser]::ParseInput(
            $fixture,'flitz-constant-shape-control.psd1',[ref]$tokens,[ref]$errors)
        Assert-CensusPredicate ($null -ne $ast -and $null -ne $tokens -and $null -ne $errors -and
            $errors.Length -eq 0 -and $tokens.Length -gt 0)
        $refused=$false
        try { $null=Get-FixedConstantTable $fixture 1 }
        catch [InvalidOperationException] { $refused=$true }
        Assert-CensusPredicate $refused
        $refusedCount++
    }
    Assert-CensusPredicate ($refusedCount -eq 8)
    return ,([ordered]@{positive=1;negative=$refusedCount;total=9;vendorBytesUsed=$false})
}
function Confirm-UtilityManifest($Held) {
    $bytes=[byte[]]::new([int]$Held.row.bytes)
    $Held.stream.Position=0
    $Held.stream.ReadExactly($bytes,0,$bytes.Length)
    Assert-CensusPredicate ($Held.stream.ReadByte() -eq -1 -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)) -ceq $Held.row.sha256)
    $value=[Text.UTF8Encoding]::new($false,$true).GetString($bytes).TrimStart([char]0xfeff)
    $manifest=Get-FixedConstantTable $value 12
    $allowed=@(
        'GUID','Author','CompanyName','Copyright','ModuleVersion','CompatiblePSEditions','PowerShellVersion',
        'CmdletsToExport','FunctionsToExport','AliasesToExport','NestedModules','HelpInfoURI'
    )
    Assert-CensusPredicate ($manifest -is [Collections.Hashtable] -and $manifest.Count -eq $allowed.Count)
    foreach($key in $manifest.Keys){Assert-CensusPredicate ($key -is [string] -and $key -cin $allowed)}
    foreach($key in @('GUID','Author','CompanyName','Copyright','ModuleVersion','PowerShellVersion','HelpInfoURI')){
        Assert-CensusPredicate ($manifest[$key] -is [string])
    }
    Assert-CensusPredicate ($manifest.GUID -ceq '1DA87E53-152B-403E-98DC-74D7B4D63D59' -and
        $manifest.Author -ceq 'PowerShell' -and $manifest.CompanyName -ceq 'Microsoft Corporation' -and
        $manifest.Copyright -ceq 'Copyright (c) Microsoft Corporation.' -and
        $manifest.ModuleVersion -ceq '7.0.0.0' -and $manifest.PowerShellVersion -ceq '3.0' -and
        $manifest.CompatiblePSEditions.Count -eq 1 -and $manifest.CompatiblePSEditions[0] -ceq 'Core' -and
        $manifest.NestedModules.Count -eq 1 -and
        $manifest.NestedModules[0] -ceq 'Microsoft.PowerShell.Commands.Utility.dll' -and
        $manifest.FunctionsToExport.Count -eq 0 -and $manifest.AliasesToExport.Count -eq 1 -and
        $manifest.AliasesToExport[0] -ceq 'fhx' -and
        $manifest.HelpInfoURI -ceq 'https://aka.ms/powershell75-help')
    Assert-CensusPredicate ($manifest.CmdletsToExport.Count -eq 118)
    $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($name in $manifest.CmdletsToExport){
        Assert-CensusPredicate ($name -is [string] -and $name -cmatch '\A[A-Za-z]{1,32}-[A-Za-z]{1,48}\z' -and
            $names.Add($name))
    }
    Assert-CensusPredicate ($names.Contains('Add-Type'))
    $orderedNames=[string[]]::new($names.Count)
    $names.CopyTo($orderedNames)
    [Array]::Sort($orderedNames,[StringComparer]::Ordinal)
    $nameBytes=[Text.Encoding]::ASCII.GetBytes([string]::Join([string][char]10,$orderedNames)+[char]10)
    Assert-CensusPredicate ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($nameBytes)) -ceq
        '07BD4261217F15A35C60A9FC2CF1F85617D97A7B4F18CD8BB07CF6372DB68941')
    Confirm-StockModulePlain $Held
    $script:UtilityManifestProfile='CLOSED_SINGLE_CONSTANT_TABLE_FIXED_NESTED_DLL'
}
function Confirm-NoUtilityLocalDll {
    # The sole admitted assembly is the fixed PSHOME role, never a sibling shadow.
    $localDll=[IO.Path]::Combine([IO.Path]::GetDirectoryName($UtilityManifest),
        'Microsoft.PowerShell.Commands.Utility.dll')
    Assert-StockModulePath ([IO.Path]::GetDirectoryName($UtilityManifest)) $true
    $missing=$false
    try{ $null=[IO.File]::GetAttributes($localDll) }
    catch [IO.FileNotFoundException]{ $missing=$true }
    Assert-CensusPredicate $missing
}
function Confirm-StockCommand([string]$Qualified,[string]$Name,[string]$Module,[string]$Assembly) {
    $cmd=Microsoft.PowerShell.Core\Get-Command -Name $Qualified -CommandType Cmdlet -ErrorAction Stop
    Assert-CensusPredicate ($cmd -is [System.Management.Automation.CmdletInfo] -and $cmd.Name -ceq $Name -and
        $cmd.ModuleName -ceq $Module -and $cmd.ImplementingType.Assembly.Location -ieq $Assembly)
    return $cmd
}

function Confirm-ExactSdkBundle($Bundle) {
    Assert-CensusPredicate ($null -ne $Bundle -and $Bundle.rootViews.Count -eq 2 -and
        $Bundle.rootViews[0] -ceq 'Registry64' -and $Bundle.rootViews[1] -ceq 'Registry32' -and
        $Bundle.matchingNameCount -eq 1 -and $Bundle.exactBundleCount -eq 1 -and !$Bundle.cacheOpened -and
        $Bundle.bundle.view -ceq 'Registry32' -and $Bundle.bundle.displayVersion -ceq $SdkDisplay -and
        $Bundle.bundle.productKeySha256 -ceq
            '0F2651C309DA075183AF18BBB0256B375AC4D1A84896E19CAB5F0CA7D278A6B8' -and
        $Bundle.bundle.publisher -ceq 'Microsoft Corporation' -and $Bundle.bundle.bundleCache -ceq 'ABSENT')
}
function Open-ObservedMakeAppxIdentity {
    Assert-ProtectedPath $MakeAppxPath $false
    $maximum = 584144
    $file = [IO.FileStream]::new($MakeAppxPath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $mark = Get-HeldStamp $file $maximum
        $digest = Get-HeldHash $file $maximum $mark
        $row = [ordered]@{
            role='makeappx-x64'; sdkFamily=$SdkFamily; bytes=$file.Length; sha256=$digest; geometry=$null;
            fileVersion='UNASSESSED'; identityRepeated=$false; nativeExecution=$false;
            priorExactHashSignature='UNASSESSED'; currentSignatureQuery='NOT_REQUESTED'; currentTrust='UNASSESSED'
        }
        $script:MakeAppx = $row
        $script:MakeAppxHeld = [ordered]@{stream=$file; maximum=$maximum; mark=$mark; row=$row}
        Assert-CensusPredicate ($file.Length -eq $maximum -and $digest -ceq
            '58D5E69FD0322F960AFBE34AFED0EDA66A5D001811EE838D1C7165130C3D55E5')
        $row.priorExactHashSignature='OBSERVED_E063_NORMAL_OS_TRUST_VALID'
        $geometry = Get-PeGeometry $file
        Assert-CensusPredicate ($geometry.machine -ceq 'AMD64' -and $geometry.pe -ceq 'PE32_PLUS' -and
            $geometry.sections -eq 8)
        $row.geometry=$geometry
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($MakeAppxPath)
        Assert-CensusPredicate ($version.FileMajorPart -eq 10 -and $version.FileMinorPart -eq 0 -and
            $version.FileBuildPart -eq 26100 -and $version.FilePrivatePart -eq 9457 -and
            $version.CompanyName -ceq 'Microsoft Corporation' -and
            $version.OriginalFilename -ieq 'makeappx.exe')
        $row.fileVersion='10.0.26100.9457'
        Assert-PathRepeat $MakeAppxPath $maximum $mark
    } catch { if($null -eq $script:MakeAppxHeld){$file.Dispose()}; throw }
}
function Confirm-ObservedMakeAppxIdentity($Held) {
    Assert-CensusPredicate ((Get-HeldHash $Held.stream $Held.maximum $Held.mark) -ceq $Held.row.sha256)
    Assert-PathRepeat $MakeAppxPath $Held.maximum $Held.mark
    $Held.row.identityRepeated = $true
}
function Get-ExactLicenseStructuralContext([byte[]]$Body) {
    $script:ContextPredicate='SCAN_HOLD'
    $probe = [FlitzSdkRtfCensus]::ScanContext($Body,128,300000,512)
    if($null -ne $probe -and $probe['accepted'] -ne $true){
        $reported=$probe['predicate']
        if($reported -cin @('CONTEXT_DEPTH_CAP','CONTEXT_TARGET_CAP','CONTEXT_FRAME','CONTEXT_PREFIX',
            'CONTEXT_TAIL','CONTEXT_ROOT','CONTEXT_PREFIX_CAP','CONTEXT_COMPLETE_PARTITION',
            'CONTEXT_TARGET_JOIN','INTERNAL_HOLD')){$script:ContextPredicate=$reported}
    }
    Assert-CensusPredicate ($null -ne $probe -and $probe['accepted'] -eq $true -and
        $probe['extentScope'] -ceq 'COMPLETE_LEXICAL_ONLY' -and $probe.ContainsKey('context'))
    $script:ContextPredicate='EXACT_PRIOR_LEXICAL_PROFILE'
    foreach($key in @('inputBytes','coveredBytes','cursorBytes','tokens','groups','maxDepth',
        'layoutBytes','textBytes','rawHighBytes','hexEscapes','controlSymbols','unknownControlSymbols',
        'starredGroups','binaryBytes','binaryControls','distinctControls','unknownControls','shapeSha256')) {
        Assert-CensusPredicate ($probe[$key] -ceq $script:Census[$key])
    }
    Assert-CensusPredicate ($probe['shapeSha256'] -ceq
        '7BFCBE6427E3DC3F6947EBDB321F07ED36B052E7E93E7F01FE4CEFF02AFE86A9' -and
        $probe['inputBytes'] -eq 248573 -and $probe['tokens'] -eq 30924 -and $probe['groups'] -eq 1955 -and
        $probe['maxDepth'] -eq 5 -and $probe['distinctControls'] -eq 356 -and
        $probe['unknownControls'] -eq 218 -and $probe['starredGroups'] -eq 230)
    $context = $probe['context']
    Assert-CensusPredicate ($context['profile'] -ceq 'COMPLETE_LEXICAL_CONTEXT_ONLY' -and
        $context['groups'] -eq 1955 -and $context['starredGroups'] -eq 230 -and
        $context['rootTokens'] + $context['tailTokens'] -eq 30924 -and
        $context['textInterpretation'] -ceq 'UNASSESSED' -and $context['governingTerms'] -ceq 'UNASSESSED')
    $script:ContextPredicate='EXACT_TARGET_ROSTER'
    $expectedTargets=[ordered]@{
        PRIOR_RESIDUAL_CONTROL_1=1; HIDDEN_CONTROL=1; FIELD=9; FIELD_INSTRUCTION=9; FIELD_RESULT=9; FIELD_DATA=9
    }
    $counts=[Collections.Generic.Dictionary[string,int]]::new([StringComparer]::Ordinal)
    foreach($row in $context['targetRows']){
        $role=$row['role']
        Assert-CensusPredicate ($role -cin @($expectedTargets.Keys) -and $row['direct'].Length -eq 7 -and
            $row['subtree'].Length -eq 7 -and $row['ancestorGroups'].Length -cin @(1,2,3,4,5) -and
            $row['ancestorGroups'].Length -eq $row['ancestorPrefixDigests'].Length)
        if(!$counts.ContainsKey($role)){$counts.Add($role,0)}
        $counts[$role]++
        if($role -ceq 'PRIOR_RESIDUAL_CONTROL_1'){Assert-CensusPredicate ($row['token'] -eq 16398)}
    }
    Assert-CensusPredicate ($context['targetRows'].Length -eq 38 -and $counts.Count -eq $expectedTargets.Count)
    foreach($role in $expectedTargets.Keys){
        Assert-CensusPredicate ($counts.ContainsKey($role) -and $counts[$role] -eq $expectedTargets[$role])
    }
    $script:ContextPredicate='EXACT_PREFIX_ROSTER'
    $expectedStars=[ordered]@{
        aftnsep=1; aftnsepc=1; bkmkend=3; bkmkstart=3; colorschememapping=1; cs=51;
        datafield=9; datastore=1; defchp=1; defpap=1; falt=108; fldinst=9; ftnsep=1; ftnsepc=1;
        latentstyles=1; listoverridetable=1; listtable=1; panose=20; pgptbl=1; pnseclvl=9;
        rsidtbl=1; themedata=1; ts=1; userprops=1; wgrffmtfilter=1; xmlnstbl=1
    }
    $expectedLists=[ordered]@{
        'PREFIX/rtf'=1; 'PREFIX/listtext'=90; 'PREFIX/leveltext'=270; 'PREFIX/levelnumbers'=270
    }
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $stars=0
    foreach($row in $context['prefixRows']){
        $role=$row['role']
        Assert-CensusPredicate ($seen.Add($role) -and $row['groups'] -gt 0 -and
            $row['direct'].Length -eq 7 -and $row['subtree'].Length -eq 7)
        if($role.StartsWith('STARRED/',[StringComparison]::Ordinal)){
            $name=$role.Substring(8)
            Assert-CensusPredicate ($name -cin @($expectedStars.Keys) -and
                $row['groups'] -eq $expectedStars[$name])
            $stars+=$row['groups']
        }
        if($role -cin @($expectedLists.Keys)){
            Assert-CensusPredicate ($row['groups'] -eq $expectedLists[$role])
        }
        Assert-CensusPredicate ($role -cne 'PREFIX/pntext')
    }
    Assert-CensusPredicate ($stars -eq 230)
    foreach($name in $expectedStars.Keys){Assert-CensusPredicate ($seen.Contains('STARRED/'+$name))}
    foreach($name in $expectedLists.Keys){Assert-CensusPredicate ($seen.Contains($name))}
    # Only a compact structural receipt may enter the public marker. No partial
    # or overly large context is retained for serialization on an error path.
    $script:ContextPredicate='CONTEXT_RECEIPT_CAP'
    $serialized = Get-CensusReceiptJson ([ordered]@{context=$context})
    Assert-CensusPredicate ($serialized.Length -gt 0 -and $serialized.Length -le 32768)
    $script:ContextPredicate='READY_FOR_HELD_REPEAT'
    return ,$context
}

function Invoke-InstalledLicenseCensus {
    $maximum = 248573
    $name = [IO.Path]::GetFileName($LicensePath)
    Assert-CensusPredicate ($name -ceq 'sdk_license.rtf')
    $basename = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
        [Text.Encoding]::ASCII.GetBytes($name)))
    Assert-CensusPredicate ($basename -ceq '5984D6A4AC02873DFD03ED4EC84D88337536E0157F6760C3411A9C0EEB1E4158')
    Assert-ProtectedPath $LicensePath $false
    $file = [IO.FileStream]::new($LicensePath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    $contextCandidate=$null
    try {
        $mark = Get-HeldStamp $file $maximum
        $digest = Get-HeldHash $file $maximum $mark
        $script:LicenseIdentity = [ordered]@{
            role='VERSION_ROOT/SDK_LICENSE'; bytes=$file.Length; sha256=$digest;
            basenameSha256=$basename; identityRepeated=$false; rawExported=$false;
            termsAssociation='REVIEW_REQUIRED'; textInterpretation='UNASSESSED'
        }
        $body = $null
        try {
            Assert-CensusPredicate ($file.Length -eq $maximum -and $digest -ceq
                '0F4A26AC9DC50066F8A1BFEAAF3F092D1B9E4791DF5487B9F3C31E7C3DC4D7F5')
            $body = [byte[]]::new($maximum)
            $file.Position = 0
            $file.ReadExactly($body,0,$body.Length)
            Assert-CensusPredicate ($file.ReadByte() -eq -1 -and
                (Get-HeldStamp $file $maximum) -ceq $mark -and
                [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)) -ceq $digest)
            $script:Phase = 'installed-license-lexical-census'
            $script:Census = [FlitzSdkRtfCensus]::Scan($body,128,300000,512)
            Assert-CensusPredicate ($script:Census['accepted'] -eq $true)
            $script:Phase = 'installed-license-structural-context-census'
            $contextCandidate=Get-ExactLicenseStructuralContext $body
        } finally {
            if ($null -ne $body) { [Array]::Clear($body,0,$body.Length) }
            try {
                Assert-CensusPredicate ((Get-HeldHash $file $maximum $mark) -ceq $digest)
                Assert-PathRepeat $LicensePath $maximum $mark
                $script:LicenseIdentity.identityRepeated = $true
            } catch { $script:PostFailures.Add('LICENSE_REPEAT_HOLD'); throw }
        }
    } finally { $file.Dispose() }
    Assert-CensusPredicate ($null -ne $script:Census -and $script:Census['accepted'] -eq $true -and
        $script:Census['extentScope'] -ceq 'COMPLETE_LEXICAL_ONLY' -and
        $script:Census['inputBytes'] -eq $maximum -and $script:Census['coveredBytes'] -eq $maximum -and
        $script:Census['cursorBytes'] -eq $maximum -and
        $script:Census['textInterpretation'] -ceq 'UNASSESSED' -and
        $script:Census['governingTerms'] -ceq 'UNASSESSED' -and $script:LicenseIdentity.identityRepeated -and
        $null -ne $contextCandidate)
    $script:ContextObservation=$contextCandidate
    $script:ContextPredicate='OBSERVED'
}
function Get-FixedOptionalNotice {
    Assert-ProtectedPath $LicenseDirectory $true
    $name = [IO.Path]::GetFileName($NoticePath)
    Assert-CensusPredicate ($name -ceq 'sdk_third_party_notices.rtf')
    $basename = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
        [Text.Encoding]::ASCII.GetBytes($name)))
    if (!(Test-OptionalOrdinary $NoticePath $false)) {
        Assert-ProtectedPath $LicenseDirectory $true
        Assert-CensusPredicate (!(Test-OptionalOrdinary $NoticePath $false))
        $script:Notice = [ordered]@{
            role='VERSION_ROOT/SDK_THIRD_PARTY_NOTICES'; state='EXACT_PATH_ABSENT_REPEATED';
            basenameSha256=$basename; identityRepeated=$true; rawExported=$false;
            contentReview='UNASSESSED'
        }
        return
    }
    Assert-ProtectedPath $NoticePath $false
    $maximum = 4MB
    $file = [IO.FileStream]::new($NoticePath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $mark = Get-HeldStamp $file $maximum
        $digest = Get-HeldHash $file $maximum $mark
        $script:Notice = [ordered]@{
            role='VERSION_ROOT/SDK_THIRD_PARTY_NOTICES'; state='EXACT_PATH_PRESENT';
            basenameSha256=$basename; bytes=$file.Length; sha256=$digest; identityRepeated=$false;
            rawExported=$false; contentReview='UNASSESSED'
        }
        try { Assert-PathRepeat $NoticePath $maximum $mark }
        finally {
            try {
                Assert-CensusPredicate ((Get-HeldHash $file $maximum $mark) -ceq $digest)
                Assert-PathRepeat $NoticePath $maximum $mark
                $script:Notice.identityRepeated = $true
            } catch { $script:PostFailures.Add('NOTICE_REPEAT_HOLD'); throw }
        }
    } finally { $file.Dispose() }
}
function Get-CensusReceiptJson($Value) {
    return [System.Text.Json.JsonSerializer]::Serialize(
        [object]$Value,[Collections.Specialized.OrderedDictionary],[System.Text.Json.JsonSerializerOptions]::new())
}
function Write-Receipt([string]$State,[int]$ExitCode) {
    $row = [ordered]@{
        schema='flitz-msix-stock-sdk-terms-lexical-census/1'; state=$State; phase=$script:Phase;
        role=$script:Role; image=$script:Image; bundle=$script:Bundle;
        registryCandidate=$script:RegistryCandidate; postFailures=$script:PostFailures.ToArray();
        stockModules=$script:ModuleRows.ToArray(); utilityManifestProfile=$script:UtilityManifestProfile;
        stockManagedModuleClosure='UNASSESSED'; utilityManifestControls=$script:UtilityManifestControls;
        utilityImportAttempted=$script:UtilityImportAttempted; utilityImportReturned=$script:UtilityImportReturned;
        utilityCommandAdmitted=$script:UtilityCommandAdmitted;
        originalCompileAttempted=$script:OriginalCompileAttempted;
        originalCompileReturned=$script:OriginalCompileReturned; originalHelperAdmitted=$script:OriginalHelperAdmitted;
        makeappx=$script:MakeAppx; controls=$script:PureControls;
        license=$script:LicenseIdentity; census=$script:Census; notice=$script:Notice;
        contextControls=$script:ContextControls; structuralContext=$script:ContextObservation;
        contextPredicate=$script:ContextPredicate;
        exactPriorLexicalObservation='cc2f44388d913590565d391b4ee4cb5125b070bc';
        exactPriorObservation='e063ac70b23df6bbd109c1b1c2b858da9e5f0df6';
        governingTerms='UNASSESSED_EXACT_REVIEW_REQUIRED'; sdkRedistribution='UNASSESSED';
        textInterpretation='UNASSESSED'; rawContentExported=$false; rendererUsed=$false;
        packageToolExecuted=$false; packageCreated=$false; signed=$false; installed=$false;
        productReady=$false; storeSubmission=$false; successor=$false
    }
    $json = Get-CensusReceiptJson $row
    Assert-CensusPredicate ($json.Length -le 131072)
    'FLITZ_MSIX_STOCK_SDK_TERMS_CENSUS ' + $json
    if($ExitCode -ne 0){throw [InvalidOperationException]::new('fixed SDK lexical census HOLD')}
}

try {
    Assert-CensusPredicate ($args.Count -eq 0 -and $IsWindows -and [Environment]::Is64BitProcess -and
        [BitConverter]::IsLittleEndian -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq
            [Runtime.InteropServices.Architecture]::X64)
    Assert-CensusPredicate ($PSVersionTable.PSEdition -ceq 'Core' -and
        $PSVersionTable.PSVersion.ToString() -ceq '7.6.11' -and
        $ExecutionContext.SessionState.LanguageMode.ToString() -ceq 'FullLanguage')
    Assert-CensusPredicate ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and
        $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
        $env:REPOSITORY_PRIVATE -ceq 'false' -and $env:PUSH_FORCED -ceq 'false' -and
        $env:PUSH_DELETED -ceq 'false' -and
        $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{40}$' -and
        $env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA -and $env:PUSH_AFTER -ceq $env:GITHUB_SHA -and
        $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
        $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
        $env:GITHUB_WORKFLOW_REF -ceq
            'strmt7/FlitzZip/.github/workflows/msix-stock-sdk-terms-census.yml@refs/heads/main')
    Assert-CensusPredicate ($env:ImageOS -ceq 'win25-vs2026' -and
        $env:ImageVersion -ceq '20261213.340.1' -and [Environment]::OSVersion.Version.Build -eq 26100)
    $script:Image = [ordered]@{ os=$env:ImageOS; version=$env:ImageVersion; build=26100 }
    foreach ($name in @(
        'CL','_CL_','LINK','_LINK_','DOTNET_STARTUP_HOOKS','DOTNET_ADDITIONAL_DEPS','DOTNET_SHARED_STORE',
        'CORECLR_ENABLE_PROFILING','CORECLR_PROFILER','CORECLR_PROFILER_PATH','CORECLR_PROFILER_PATH_32',
        'CORECLR_PROFILER_PATH_64','COR_ENABLE_PROFILING','COR_PROFILER','COR_PROFILER_PATH',
        'COR_PROFILER_PATH_32','COR_PROFILER_PATH_64','DEVPATH','__COMPAT_LAYER'
    )) {
        Assert-CensusPredicate ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable($name,'Process')))
    }
    $self = [Diagnostics.Process]::GetCurrentProcess()
    try { $engineImage = $self.MainModule.FileName } finally { $self.Dispose() }
    Assert-CensusPredicate ($engineImage -ieq 'C:\Program Files\PowerShell\7\pwsh.exe' -and
        [System.Management.Automation.PSObject].Assembly.Location -ieq
            'C:\Program Files\PowerShell\7\System.Management.Automation.dll')
    Assert-CensusPredicate ([string]::Equals($PSHOME,$StockPsRoot,[StringComparison]::OrdinalIgnoreCase))
    $oldModulePath=$env:PSModulePath
    $changedModulePath=$false
    try {
        $script:Phase='stock-utility-manifest-controls'
        $script:Role='original-constant-shape-controls'
        $script:UtilityManifestControls=Test-ConstantManifestShape
        Assert-CensusPredicate ($script:UtilityManifestControls.total -eq 9 -and
            $script:UtilityManifestControls.positive -eq 1 -and $script:UtilityManifestControls.negative -eq 8)
        $script:Phase='stock-utility-admission'
        $script:Role='utility-manifest'
        $manifestHeld=Open-StockModuleRole 'utility-manifest' $UtilityManifest 65536
        Confirm-UtilityManifest $manifestHeld
        Confirm-NoUtilityLocalDll
        $script:Role='utility-assembly'
        $assemblyHeld=Open-StockModuleRole 'utility-assembly' $UtilityAssembly 32MB
        Confirm-StockModulePlain $assemblyHeld
        $version=[Diagnostics.FileVersionInfo]::GetVersionInfo($UtilityAssembly)
        Assert-CensusPredicate ($version.FileMajorPart -eq 7 -and $version.FileMinorPart -eq 6 -and
            $version.FileBuildPart -eq 11 -and $version.FilePrivatePart -ge 0 -and
            $version.FilePrivatePart -le 65535 -and $version.CompanyName -ceq 'Microsoft Corporation' -and
            $version.OriginalFilename -ieq 'Microsoft.PowerShell.Commands.Utility.dll')
        $assemblyHeld.row.fileVersion=('7.6.11.{0}' -f $version.FilePrivatePart)
        $env:PSModulePath=$StockModules
        $changedModulePath=$true
        $PSModuleAutoLoadingPreference='None'
        $script:Phase='stock-utility-local-import'
        $script:Role='utility-add-type'
        $core='Microsoft.PowerShell.Core'
        $sma=[IO.Path]::Combine($StockPsRoot,'System.Management.Automation.dll')
        $import=Confirm-StockCommand ($core+'\Import-Module') 'Import-Module' $core $sma
        $script:UtilityImportAttempted=$true
        & $import -Name $UtilityManifest -Scope Local -Cmdlet Add-Type -ErrorAction Stop
        $script:UtilityImportReturned=$true
        $utility='Microsoft.PowerShell.Utility'
        $script:UtilityAddType=Confirm-StockCommand ($utility+'\Add-Type') 'Add-Type' $utility $UtilityAssembly
        $script:UtilityCommandAdmitted=$true
        Assert-CensusPredicate ($PSModuleAutoLoadingPreference -ceq 'None' -and $env:PSModulePath -ceq $StockModules)
        $script:Phase='stock-identity-helper'
        Initialize-HandleObserver
        foreach($moduleHeld in $script:ModuleHolds){
            Confirm-StockModulePlain $moduleHeld
            $moduleHeld.native=Get-HeldStamp $moduleHeld.stream $moduleHeld.maximum
            Confirm-StockModuleNative $moduleHeld
            # The post-actor repeat is distinct from this admission repeat.
            $moduleHeld.row.identityRepeated=$false
        }
        Confirm-NoUtilityLocalDll
        $script:Phase='authored-lexical-controls'
        $script:Role='original-census-controls'
        $script:PureControls=[FlitzSdkRtfCensus]::RunControls()
        Assert-CensusPredicate ($script:PureControls['accepted'] -eq $true -and
            $script:PureControls['total'] -eq 38 -and $script:PureControls['positive'] -eq 15 -and
            $script:PureControls['negative'] -eq 23 -and !$script:PureControls['actualVendorBytesUsed'])
        $script:Phase='authored-structural-context-controls'
        $script:Role='original-context-controls'
        $script:ContextControls=[FlitzSdkRtfCensus]::RunContextControls()
        Assert-CensusPredicate ($script:ContextControls['accepted'] -eq $true -and
            $script:ContextControls['total'] -eq 10 -and $script:ContextControls['positive'] -eq 7 -and
            $script:ContextControls['negative'] -eq 3 -and !$script:ContextControls['actualVendorBytesUsed'])
        $script:Phase = 'sdk-registry'
        $script:Role = 'sdk-26100-bundle'
        $script:Bundle = Get-SdkRegistry
        Confirm-ExactSdkBundle $script:Bundle
        $script:Phase = 'exact-prior-stock-tool-identity'
        $script:Role = 'makeappx-x64'
        Open-ObservedMakeAppxIdentity
        $script:Phase = 'installed-license-admission'
        $script:Role = 'VERSION_ROOT/SDK_LICENSE'
        Assert-ProtectedPath $LicenseDirectory $true
        Invoke-InstalledLicenseCensus
        $script:Phase = 'fixed-optional-notice-observation'
        $script:Role = 'VERSION_ROOT/SDK_THIRD_PARTY_NOTICES'
        Get-FixedOptionalNotice
        $script:Phase = 'held-repeat'
        $script:Role = 'none'
    } finally {
        if ($null -ne $script:MakeAppxHeld) {
            try { Confirm-ObservedMakeAppxIdentity $script:MakeAppxHeld }
            catch { $script:PostFailures.Add('MAKEAPPX_REPEAT_HOLD') }
            finally { $script:MakeAppxHeld.stream.Dispose() }
        }
        if ($null -ne $script:Bundle) {
            try {
                $again = Get-SdkRegistry
                Confirm-ExactSdkBundle $again
                Assert-CensusPredicate ((Get-CensusReceiptJson $again) -ceq (Get-CensusReceiptJson $script:Bundle))
            } catch { $script:PostFailures.Add('REGISTRY_REPEAT_HOLD') }
        }
        foreach($moduleHeld in $script:ModuleHolds){
            try{
                $moduleHeld.row.plainRepeated=$false
                Confirm-StockModulePlain $moduleHeld
                if($null -ne $moduleHeld.native){Confirm-StockModuleNative $moduleHeld}
            }catch{$script:PostFailures.Add('UTILITY_REPEAT_HOLD_'+$moduleHeld.row.role)}
            finally{$moduleHeld.stream.Dispose()}
        }
        if($changedModulePath){
            try{Confirm-NoUtilityLocalDll}
            catch{$script:PostFailures.Add('UTILITY_SHADOW_REPEAT_HOLD')}
            $env:PSModulePath=$oldModulePath
        }
        Assert-CensusPredicate ($script:PostFailures.Count -eq 0)
    }
    Assert-CensusPredicate ($script:ModuleRows.Count -eq 2 -and $script:ModuleRows[0].plainRepeated -and
        $script:ModuleRows[1].plainRepeated -and $script:ModuleRows[0].identityRepeated -and
        $script:ModuleRows[1].identityRepeated -and $script:MakeAppx.identityRepeated -and
        $script:LicenseIdentity.identityRepeated -and
        $script:Notice.identityRepeated -and $script:Census['accepted'] -eq $true -and
        $null -ne $script:ContextObservation -and $script:ContextControls['accepted'] -eq $true)
    $script:Phase = 'review-required'
    $script:Role = 'none'
    Write-Receipt 'INERT_LEXICAL_CENSUS_OBSERVED_TERMS_UNASSESSED' 0
} catch {
    # Only closed phase/role/predicate/receipt fields; no raw exception or path.
    Write-Receipt 'HOLD' 78
}
