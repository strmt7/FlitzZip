# Original nonshipping fixed installed SDK RTF lexical, context, property and causal census.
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
$script:PropertyControls = $null
$script:PropertyPredicate = 'UNASSESSED'
$script:PendingProperty = $null
$script:PropertyObservation = $null
$script:CausalControls = $null
$script:CausalPredicate = 'UNASSESSED'
$script:PendingCausal = $null
$script:CausalObservation = $null
$script:Notice = $null
$script:NoticeHeld = $null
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

    // Private, source-only token/event bridge for a later installed property census.
    // No token names, values, individual IDs or bytes leave this object.
    private sealed class PropertyToken
    {
        public int Kind,Group,Extent;
        public string Name;
        public int? Value;
    }
    private sealed class PropertyFrame
    {
        public int Parent;
        public string First,Role;
        public bool Prefix=true,Star;
        public readonly System.Collections.Generic.List<int> Children=
            new System.Collections.Generic.List<int>();
        public readonly System.Collections.Generic.List<int> Direct=
            new System.Collections.Generic.List<int>();
    }
    private sealed class PropertyScope
    {
        private const int GroupCap=8192;
        private const int PropertyTokenCap=300000;
        private readonly bool causalEnabled;
        public System.Collections.Generic.Dictionary<string,object> CausalReceipt {get;private set;}
        public PropertyScope(bool causal=false){causalEnabled=causal;}
        private readonly System.Collections.Generic.List<PropertyFrame> frames=
            new System.Collections.Generic.List<PropertyFrame>();
        private readonly System.Collections.Generic.List<PropertyToken> events=
            new System.Collections.Generic.List<PropertyToken>();
        private readonly System.Collections.Generic.List<int> stack=
            new System.Collections.Generic.List<int>();
        private int covered;

        private static readonly string[] RoleNames={
            "BODY_CANDIDATE","HEADER_DECLARATION","STYLE_DECLARATION","FONT_DECLARATION",
            "LIST_DECLARATION","LIST_PREFIX","FIELD","FIELD_INSTRUCTION","FIELD_RESULT",
            "FIELD_PAYLOAD","OTHER_DESTINATION_UNASSESSED","STARRED_UNASSESSED"
        };
        private static System.Collections.Generic.HashSet<string> Set(params string[] names)
        {
            return new System.Collections.Generic.HashSet<string>(names,System.StringComparer.Ordinal);
        }
        private static readonly System.Collections.Generic.HashSet<string> Header=Set(
            "colortbl","info","filetbl","revtbl","rsidtbl","latentstyles","colorschememapping",
            "defchp","defpap","generator","themedata","datastore","xmlnstbl","mmathPr","mMathPr");
        private static readonly System.Collections.Generic.HashSet<string> Other=Set(
            "header","headerf","headerl","headerr","headery","footer","footerf","footerl","footerr",
            "footery","footnote","annotation","comment","pict","object","objdata","upr","ud","htmltag",
            "formfield","bkmkstart","bkmkend","index","xe","tc","tcn","shp","shpinst","shprslt");
        private static readonly System.Collections.Generic.HashSet<string> TextWords=Set(
            "u","par","line","tab","cell","row","page","sect","column","bullet","emdash","endash",
            "emspace","enspace","qmspace","lquote","rquote","ldblquote","rdblquote","ltrmark",
            "rtlmark","zwj","zwnj","chftn","chdate","chdpl","chdpa","chtime","chpgn","chftnsep",
            "chftnsepc");
        private static readonly System.Collections.Generic.HashSet<string> StyleStar=Set("cs","ds","ts","keycode");
        private static readonly System.Collections.Generic.HashSet<string> FontStar=Set("panose","fname","falt");

        public void Token(int kind,int flags,int begin,int end,int bodyLength,int depth,string name,int? value)
        {
            Need(begin==covered && end>begin && end<=bodyLength && events.Count<PropertyTokenCap,
                "PROPERTY_TOKEN_EXTENT");
            covered=end;
            Need(kind>=1 && kind<=8,"PROPERTY_TOKEN_KIND");
            Need((kind==4 && name!=null && ((flags&1)!=0)==value.HasValue) ||
                (kind!=4 && name==null && !value.HasValue),"PROPERTY_TOKEN_WORD_JOIN");
            var item=new PropertyToken{Kind=kind,Extent=end-begin,Name=name??"",Value=value};
            if(kind==1)
            {
                Need(frames.Count<GroupCap && stack.Count<DepthLimit && depth==stack.Count+1,
                    "PROPERTY_GROUP_BOUND");
                int parent=stack.Count==0?-1:stack[stack.Count-1];
                int group=frames.Count;
                frames.Add(new PropertyFrame{Parent=parent});
                if(parent>=0)
                {
                    frames[parent].Children.Add(group);
                    frames[parent].Prefix=false;
                }
                stack.Add(group);item.Group=group;events.Add(item);return;
            }
            if(kind==2)
            {
                Need(stack.Count>0 && depth==stack.Count,"PROPERTY_GROUP_STACK");
                item.Group=stack[stack.Count-1];stack.RemoveAt(stack.Count-1);events.Add(item);return;
            }
            Need(depth==stack.Count,"PROPERTY_GROUP_STACK");
            item.Group=stack.Count==0?-1:stack[stack.Count-1];
            if(kind==5)item.Name=flags==1?"STAR":flags==4?"SYMBOL_UNASSESSED":"SYMBOL";
            int ordinal=events.Count;events.Add(item);
            if(item.Group<0){Need(kind==3,"PROPERTY_TRAILING_LAYOUT");return;}
            PropertyFrame frame=frames[item.Group];frame.Direct.Add(ordinal);
            if(kind==5 && flags==1)
            {
                Need(frame.Prefix && !frame.Star,"PROPERTY_STAR_POSITION");
                frame.Star=true;
            }
            else if(kind!=3 && frame.Prefix)
            {
                if(kind==4)frame.First=name;
                frame.Prefix=false;
            }
        }

        // This is only the complete token and role partition. Later declaration
        // and state algorithms consume the same private events, not another parse.
        private void Classify()
        {
            for(int i=0;i<frames.Count;i++)
            {
                PropertyFrame frame=frames[i];int parent=frame.Parent;string first=frame.First;
                Need(parent<i && (i==0?parent==-1:parent>=0),"PROPERTY_FRAME_PARENT");
                string inherited=parent<0?"BODY_CANDIDATE":frames[parent].Role;
                string role;
                if(first=="fonttbl" && parent==0)role="FONT_DECLARATION";
                else if(first=="stylesheet" && parent==0)role="STYLE_DECLARATION";
                else if((first=="listtable" || first=="listoverridetable") && parent==0)
                    role="LIST_DECLARATION";
                else if(Header.Contains(first) && parent==0)role="HEADER_DECLARATION";
                else if(first=="field")role="FIELD";
                else if(first=="fldinst")role="FIELD_INSTRUCTION";
                else if(first=="fldrslt")role="FIELD_RESULT";
                else if(first=="datafield")role="FIELD_PAYLOAD";
                else if(first=="listtext")role="LIST_PREFIX";
                else if(Other.Contains(first))role="OTHER_DESTINATION_UNASSESSED";
                else if(frame.Star)
                {
                    if(inherited=="STYLE_DECLARATION" && StyleStar.Contains(first))role=inherited;
                    else if(inherited=="FONT_DECLARATION" && FontStar.Contains(first))role=inherited;
                    else role="STARRED_UNASSESSED";
                }
                else role=inherited;
                frame.Role=role;
            }
        }
        private sealed class RoleCount
        {
            public int Groups,Tokens,TextTokens,TextBytes,Hex,Symbols,TextWords,BinaryTokens,BinaryBytes;
            public System.Collections.Generic.Dictionary<string,object> Receipt()
            {
                return new System.Collections.Generic.Dictionary<string,object>{
                    {"groups",Groups},{"tokens",Tokens},{"raw_text_tokens",TextTokens},
                    {"raw_text_bytes",TextBytes},{"hex_tokens",Hex},{"symbol_tokens",Symbols},
                    {"text_word_tokens",TextWords},{"binary_tokens",BinaryTokens},{"binary_bytes",BinaryBytes}
                };
            }
        }
        private static bool ContentToken(PropertyToken token)
        {
            return token.Kind==6 || token.Kind==7 || token.Kind==5 && token.Name!="STAR" ||
                token.Kind==4 && TextWords.Contains(token.Name);
        }
        private System.Collections.Generic.List<int?> Values(PropertyFrame frame,string name)
        {
            var values=new System.Collections.Generic.List<int?>();
            foreach(int i in frame.Direct)
            {
                PropertyToken token=events[i];
                if(token.Kind==4 && token.Name==name)values.Add(token.Value);
            }
            return values;
        }
        private System.Collections.Generic.HashSet<string> Words(PropertyFrame frame)
        {
            var words=Set();
            foreach(int i in frame.Direct)if(events[i].Kind==4)words.Add(events[i].Name);
            return words;
        }
        private bool One(PropertyFrame frame,string name,int? fallback,out int? value)
        {
            var found=Values(frame,name);
            value=found.Count==0?fallback:found.Count==1?found[0]:null;
            return found.Count==0 || found.Count==1 && value.HasValue;
        }
        private System.Collections.Generic.List<int> ChildRoles(PropertyFrame frame,string name)
        {
            var children=new System.Collections.Generic.List<int>();
            foreach(int i in frame.Children)if(frames[i].First==name)children.Add(i);
            return children;
        }
        private static System.Collections.Generic.Dictionary<string,int> Counters(params string[] names)
        {
            var result=new System.Collections.Generic.Dictionary<string,int>(System.StringComparer.Ordinal);
            foreach(string name in names)result.Add(name,0);
            return result;
        }
        private System.Collections.Generic.Dictionary<string,int> FieldProperties()
        {
            var counters=Counters("fields","matched_instruction_result_pairs","unresolved_pairs","instructions",
                "results","payloads","direct_content_fields","payloads_under_instruction","orphan_payloads",
                "standalone_instruction_or_result","nested_fields");
            var pairs=new System.Collections.Generic.HashSet<int>();
            foreach(PropertyFrame frame in frames)
            {
                if(frame.First=="field")
                {
                    counters["fields"]++;
                    var instructions=ChildRoles(frame,"fldinst");var results=ChildRoles(frame,"fldrslt");
                    bool directContent=false;
                    foreach(int i in frame.Direct)
                    {
                        PropertyToken token=events[i];
                        if(ContentToken(token) || token.Kind==8)directContent=true;
                    }
                    if(directContent)counters["direct_content_fields"]++;
                    if(instructions.Count==1 && results.Count==1 && frame.Children.Count==2 &&
                        frames[instructions[0]].Star && !frames[results[0]].Star &&
                        instructions[0]<results[0] && !frame.Star && !directContent)
                    {
                        counters["matched_instruction_result_pairs"]++;
                        Need(pairs.Add(instructions[0]) && pairs.Add(results[0]),"PROPERTY_FIELD_PAIR_JOIN");
                    }
                    else counters["unresolved_pairs"]++;
                    int parent=frame.Parent;
                    while(parent>=0)
                    {
                        if(frames[parent].First=="field"){counters["nested_fields"]++;break;}
                        parent=frames[parent].Parent;
                    }
                }
                if(frame.First=="fldinst")counters["instructions"]++;
                if(frame.First=="fldrslt")counters["results"]++;
                if(frame.First=="datafield")
                {
                    counters["payloads"]++;int parent=frame.Parent;
                    while(parent>=0 && frames[parent].First!="fldinst" &&
                        frames[parent].First!="field" && frames[parent].First!="fldrslt")
                        parent=frames[parent].Parent;
                    if(parent>=0 && frames[parent].First=="fldinst" && frame.Star)
                        counters["payloads_under_instruction"]++;
                    else counters["orphan_payloads"]++;
                }
            }
            counters["standalone_instruction_or_result"]=counters["instructions"]+counters["results"]-pairs.Count;
            return counters;
        }

        private const int TableCap=2048;
        private sealed class ListGeometry
        {
            public readonly System.Collections.Generic.Dictionary<int,int> Overrides=
                new System.Collections.Generic.Dictionary<int,int>();
            public System.Collections.Generic.Dictionary<string,int> Counts;
        }
        private ListGeometry Lists()
        {
            var tables=ChildRoles(frames[0],"listtable");
            var overrideTables=ChildRoles(frames[0],"listoverridetable");
            var counts=Counters("definition_tables","override_tables","definitions",
                "valid_unique_definitions",
                "ambiguous_definitions","levels","paired_level_text_numbers","unresolved_level_pairs","overrides",
                "valid_unique_overrides","ambiguous_overrides","prefix_groups","ls_refs","no_list_ls_refs",
                "ilvl_refs","unresolved_ls_refs","unresolved_ilvl_refs");
            counts["definition_tables"]=tables.Count;counts["override_tables"]=overrideTables.Count;
            foreach(PropertyFrame frame in frames)if(frame.First=="listtext")counts["prefix_groups"]++;
            var lists=new System.Collections.Generic.Dictionary<int,int>();
            var badIds=new System.Collections.Generic.HashSet<int>();
            foreach(int table in tables)
            {
                foreach(int i in ChildRoles(frames[table],"list"))
                {
                    PropertyFrame frame=frames[i];counts["definitions"]++;
                    Need(counts["definitions"]<=TableCap,"PROPERTY_LIST_TABLE_BOUND");
                    int? lid,simple;
                    bool ok=One(frame,"listid",null,out lid),okSimple=One(frame,"listsimple",0,out simple);
                    bool simplePresent=Values(frame,"listsimple").Count!=0;
                    var hybrid=Values(frame,"listhybrid");var levels=ChildRoles(frame,"listlevel");
                    counts["levels"]+=levels.Count;bool pairs=true,hybridValid=true;
                    foreach(int? item in hybrid)if(item.HasValue)hybridValid=false;
                    foreach(int level in levels)
                    {
                        PropertyFrame group=frames[level];
                        if(ChildRoles(group,"leveltext").Count==1 && ChildRoles(group,"levelnumbers").Count==1)
                            counts["paired_level_text_numbers"]++;
                        else{pairs=false;counts["unresolved_level_pairs"]++;}
                    }
                    bool geometry=okSimple && (simple==0 || simple==1) && hybrid.Count<=1 && hybridValid &&
                        !(simplePresent && hybrid.Count!=0) && levels.Count==(simple==1?1:9);
                    if(!ok || !lid.HasValue || lid.Value>=-5 && lid.Value<=-1 || !geometry || !pairs ||
                        lists.ContainsKey(lid.Value) || badIds.Contains(lid.Value))
                    {
                        counts["ambiguous_definitions"]++;
                        if(lid.HasValue)badIds.Add(lid.Value);
                    }
                    else lists.Add(lid.Value,levels.Count);
                }
            }
            foreach(int id in badIds)lists.Remove(id);
            if(tables.Count!=1)lists.Clear();
            counts["valid_unique_definitions"]=lists.Count;
            var result=new ListGeometry{Counts=counts};
            var badOverrides=new System.Collections.Generic.HashSet<int>();
            foreach(int table in overrideTables)
            {
                foreach(int i in ChildRoles(frames[table],"listoverride"))
                {
                    PropertyFrame frame=frames[i];counts["overrides"]++;
                    Need(counts["overrides"]<=TableCap,"PROPERTY_OVERRIDE_TABLE_BOUND");
                    int? lid,ls,count;int listLevelCount;
                    bool okLid=One(frame,"listid",null,out lid),okLs=One(frame,"ls",null,out ls);
                    bool okCount=One(frame,"listoverridecount",null,out count);
                    var levels=ChildRoles(frame,"lfolevel");
                    if(!okLid || !okLs || !okCount || !lid.HasValue ||
                        !lists.TryGetValue(lid.Value,out listLevelCount) || !ls.HasValue ||
                        ls.Value<1 || ls.Value>2000 || !(count==0 || count==listLevelCount) ||
                        levels.Count!=count || result.Overrides.ContainsKey(ls.Value) ||
                        badOverrides.Contains(ls.Value))
                    {
                        counts["ambiguous_overrides"]++;
                        if(ls.HasValue)badOverrides.Add(ls.Value);
                    }
                    else result.Overrides.Add(ls.Value,listLevelCount);
                }
            }
            foreach(int id in badOverrides)result.Overrides.Remove(id);
            if(overrideTables.Count!=1)result.Overrides.Clear();
            counts["valid_unique_overrides"]=result.Overrides.Count;
            return result;
        }

        private static readonly System.Collections.Generic.HashSet<string> FontTheme=Set(
            "flomajor","fhimajor","fdbmajor","fbimajor","flominor","fhiminor","fdbminor","fbiminor");
        private static readonly System.Collections.Generic.Dictionary<int,int> CharsetCpg=
            new System.Collections.Generic.Dictionary<int,int>{
                {0,1252},{77,10000},{78,10001},{79,10003},{80,10008},{81,10002},{83,10005},
                {84,10004},{85,10006},{86,10081},{87,10021},{88,10029},{89,10007},{128,932},
                {129,949},{130,1361},{134,936},{136,950},{161,1253},{162,1254},{163,1258},
                {177,1255},{178,1256},{186,1257},{204,1251},{222,874},{238,1250},{254,437},{255,850}
            };
        private sealed class FontEntry
        {
            public int? Codepage;
            public string Kind;
            public bool Theme;
        }
        private sealed class FontGeometry
        {
            public readonly System.Collections.Generic.Dictionary<int,FontEntry> Entries=
                new System.Collections.Generic.Dictionary<int,FontEntry>();
            public System.Collections.Generic.Dictionary<string,int> Counts;
        }
        private FontGeometry Fonts()
        {
            var tables=ChildRoles(frames[0],"fonttbl");
            var counts=Counters("tables","definitions","valid_unique","ambiguous","duplicate_ids",
                "explicit_cpg","charset_cpg","unresolved_cpg","theme_related","direct_refs","associated_refs",
                "unresolved_refs","direct_default_refs");
            counts["tables"]=tables.Count;var result=new FontGeometry{Counts=counts};
            var ambiguous=new System.Collections.Generic.HashSet<int>();
            foreach(int table in tables)
            {
                foreach(int i in frames[table].Children)
                {
                    PropertyFrame frame=frames[i];counts["definitions"]++;
                    Need(counts["definitions"]<=TableCap,"PROPERTY_FONT_TABLE_BOUND");
                    int? id,charset,cpg;
                    bool okId=One(frame,"f",null,out id);
                    bool okCharset=One(frame,"fcharset",null,out charset),okCpg=One(frame,"cpg",null,out cpg);
                    bool theme=Words(frame).Overlaps(FontTheme);
                    if(theme)counts["theme_related"]++;
                    if(!okId || !id.HasValue || id.Value<0 || id.Value>32767 ||
                        !(frame.First=="f" || FontTheme.Contains(frame.First)) ||
                        !okCharset || !okCpg || charset.HasValue && (charset.Value<0 || charset.Value>255) ||
                        cpg.HasValue && (cpg.Value<1 || cpg.Value>65535))
                    {
                        counts["ambiguous"]++;
                        foreach(int? item in Values(frame,"f"))if(item.HasValue)ambiguous.Add(item.Value);
                        continue;
                    }
                    if(result.Entries.ContainsKey(id.Value) || ambiguous.Contains(id.Value))
                    {
                        counts["duplicate_ids"]++;ambiguous.Add(id.Value);continue;
                    }
                    var entry=new FontEntry{Theme=theme};int mapped;
                    if(cpg.HasValue){entry.Codepage=cpg;entry.Kind="EXPLICIT";counts["explicit_cpg"]++;}
                    else if(charset.HasValue && CharsetCpg.TryGetValue(charset.Value,out mapped))
                    {
                        entry.Codepage=mapped;entry.Kind="CHARSET";counts["charset_cpg"]++;
                    }
                    else{entry.Kind="UNRESOLVED";counts["unresolved_cpg"]++;}
                    result.Entries.Add(id.Value,entry);
                }
            }
            foreach(int id in ambiguous)result.Entries.Remove(id);
            if(tables.Count!=1)result.Entries.Clear();
            counts["valid_unique"]=result.Entries.Count;
            return result;
        }

        private static readonly string[] StyleKinds={"cs","ds","s","ts"};
        private sealed class StyleEntry
        {
            public string Kind;
            public int Base;
            public bool? Hidden;
            public int? Linked;
        }
        private sealed class StyleGeometry
        {
            public readonly System.Collections.Generic.Dictionary<int,StyleEntry> Entries=
                new System.Collections.Generic.Dictionary<int,StyleEntry>();
            public readonly System.Collections.Generic.Dictionary<int,string> Hides=
                new System.Collections.Generic.Dictionary<int,string>();
            public System.Collections.Generic.Dictionary<string,int> Counts;
        }
        private StyleGeometry Styles()
        {
            var tables=ChildRoles(frames[0],"stylesheet");
            var counts=Counters("tables","definitions","valid_unique","ambiguous","duplicate_ids",
                "resolved_base_chains","unresolved_base_chains","cycle_chains","hidden_chain_on",
                "hidden_chain_off","hidden_chain_unspecified","style_refs","unresolved_refs","additive",
                "style_menu_visibility_controls","linked_style_refs","unresolved_linked_refs");
            counts["tables"]=tables.Count;var result=new StyleGeometry{Counts=counts};
            var ambiguous=new System.Collections.Generic.HashSet<int>();
            var menu=Set("shidden","ssemihidden","sunhideused");
            foreach(int table in tables)
            {
                foreach(int i in frames[table].Children)
                {
                    PropertyFrame frame=frames[i];counts["definitions"]++;
                    Need(counts["definitions"]<=TableCap,"PROPERTY_STYLE_TABLE_BOUND");
                    var identifiers=new System.Collections.Generic.List<System.Tuple<string,int?>>();
                    foreach(string name in StyleKinds)
                    {
                        foreach(int? value in Values(frame,name))
                            identifiers.Add(System.Tuple.Create(name,value));
                    }
                    if(identifiers.Count==0)identifiers.Add(System.Tuple.Create("s",(int?)0));
                    string kind=identifiers[0].Item1;int? id=identifiers[0].Item2,baseId,linked;
                    bool okBase=One(frame,"sbasedon",222,out baseId),okLink=One(frame,"slink",null,out linked);
                    var hidden=Values(frame,"v");var additive=Values(frame,"additive");
                    bool hiddenValid=true,additiveValid=true;
                    foreach(int? val in hidden)if(val.HasValue && val!=0 && val!=1)hiddenValid=false;
                    foreach(int? val in additive)if(val.HasValue)additiveValid=false;
                    bool firstOk=frame.First==kind && (kind=="s" || frame.Star) ||
                        identifiers.Count==1 && kind=="s" && id==0 && Values(frame,"s").Count==0 && !frame.Star;
                    if(identifiers.Count!=1 || !id.HasValue || id.Value<-32768 || id.Value>32767 ||
                        !firstOk || !okBase || !baseId.HasValue || baseId.Value<-32768 || baseId.Value>32767 ||
                        hidden.Count>1 || !hiddenValid || additive.Count>1 || !additiveValid || !okLink)
                    {
                        counts["ambiguous"]++;
                        foreach(var ident in identifiers)if(ident.Item2.HasValue)ambiguous.Add(ident.Item2.Value);
                        continue;
                    }
                    if(result.Entries.ContainsKey(id.Value) || ambiguous.Contains(id.Value))
                    {
                        counts["duplicate_ids"]++;ambiguous.Add(id.Value);continue;
                    }
                    if(additive.Count!=0)counts["additive"]++;
                    if(Words(frame).Overlaps(menu))counts["style_menu_visibility_controls"]++;
                    result.Entries.Add(id.Value,new StyleEntry{
                        Kind=kind,Base=baseId.Value,Hidden=hidden.Count==0?(bool?)null:hidden[0]!=0,Linked=linked
                    });
                }
            }
            foreach(int id in ambiguous)result.Entries.Remove(id);
            if(tables.Count!=1)result.Entries.Clear();
            counts["valid_unique"]=result.Entries.Count;
            foreach(var pair in result.Entries)
            {
                if(pair.Value.Linked.HasValue)
                {
                    counts["linked_style_refs"]++;
                    if(!result.Entries.ContainsKey(pair.Value.Linked.Value))counts["unresolved_linked_refs"]++;
                }
                int current=pair.Key;var seen=new System.Collections.Generic.HashSet<int>();
                bool? first=null;string unresolved="bound";
                for(int d=0;d<128;d++)
                {
                    if(!seen.Add(current)){unresolved="cycle";break;}
                    StyleEntry entry;
                    if(!result.Entries.TryGetValue(current,out entry)){unresolved="missing";break;}
                    if(!first.HasValue && entry.Hidden.HasValue)first=entry.Hidden;
                    if(entry.Base==222){unresolved=null;break;}
                    current=entry.Base;
                }
                string role;
                if(unresolved!=null)
                {
                    counts["unresolved_base_chains"]++;
                    if(unresolved=="cycle")counts["cycle_chains"]++;
                    role="UNRESOLVED";
                }
                else
                {
                    counts["resolved_base_chains"]++;
                    if(!first.HasValue){counts["hidden_chain_unspecified"]++;role="UNSPECIFIED";}
                    else if(first.Value){counts["hidden_chain_on"]++;role="ON";}
                    else{counts["hidden_chain_off"]++;role="OFF";}
                }
                result.Hides.Add(pair.Key,role);
            }
            return result;
        }

        private sealed class PropertyState
        {
            public int? Font,PStyle,CStyle,Uc,Ls;
            public string FontOrigin,DirectHidden;
            public bool Association,FontUnknown,StyleUnknown,Special,PStyleUnresolved,CStyleUnresolved;
            public int CausalStyle,CausalSpecial,CausalAssociation;
            public string CausalFont;
            public PropertyState Copy(){return (PropertyState)MemberwiseClone();}
        }
        private static string Hide(StyleGeometry styles,int? value,bool unresolved)
        {
            if(unresolved)return "UNRESOLVED";
            if(!value.HasValue)return "NONE";
            string role;
            return styles.Hides.TryGetValue(value.Value,out role)?role:"UNRESOLVED";
        }
        private static readonly System.Collections.Generic.HashSet<string> CandidateRoles=Set(
            "BODY_CANDIDATE","FIELD_RESULT","LIST_PREFIX");
        private static readonly System.Collections.Generic.HashSet<string> StyleNames=Set("s","cs","ds","ts");
        private static readonly System.Collections.Generic.HashSet<string> HiddenSpecial=Set(
            "webhidden","deleted","revised","av");
        private static readonly System.Collections.Generic.HashSet<string> Associated=Set(
            "loch","hich","dbch","ltrch","rtlch","cchs","fcs","cpg","fcharset");

        // Separate diagnostics for the original conservative state. These
        // masks never resolve a codepage, hidden state, display or legal text.
        private static readonly string[] VisibilityFirstNames={
            "HIDDEN_DIRECT","HIDDEN_PARAGRAPH_STYLE","HIDDEN_CHARACTER_STYLE",
            "UNRESOLVED_DIRECT","UNRESOLVED_PARAGRAPH_STYLE","UNRESOLVED_CHARACTER_STYLE",
            "UNRESOLVED_UNKNOWN_CONTROL","UNRESOLVED_UNSUPPORTED_STYLE","UNRESOLVED_SPECIAL",
            "NO_TRACKED_HIDDEN_EVIDENCE"
        };
        private static readonly string[] EncodingFirstNames={
            "ASSOCIATION_ACTIVE","SPECIAL_ACTIVE","FONT_STATE_UNKNOWN","FONT_ID_UNRESOLVED",
            "CODEPAGE_UNRESOLVED","THEME_UNASSESSED","DEFAULT_DECLARED","DIRECT_EXPLICIT","DIRECT_CHARSET"
        };
        private static readonly string[] AssociationNames={
            "af","loch","hich","dbch","ltrch","rtlch","cchs","fcs","cpg","fcharset"
        };
        private static readonly string[] SpecialNames={"webhidden","deleted","revised","av"};
        private static readonly string[] UnknownFontNames={
            "DEFAULT_DECLARATION","PARAGRAPH_RESET","STYLE_SELECTION","DIRECT_REF"
        };
        private static int Bit(string[] names,string name)
        {
            int index=System.Array.IndexOf(names,name);
            Need(index>=0 && index<names.Length,"CAUSAL_MASK_NAME");
            return 1<<index;
        }
        private sealed class CausalCounts
        {
            private static System.Collections.Generic.Dictionary<string,int> Slice(
                string[] names,int count,bool uppercase=false)
            {
                var result=new System.Collections.Generic.Dictionary<string,int>(System.StringComparer.Ordinal);
                Need(count>=0 && count<=names.Length,"CAUSAL_ROSTER");
                for(int i=0;i<count;i++)result.Add(uppercase?names[i].ToUpperInvariant():names[i],0);
                return result;
            }
            private readonly System.Collections.Generic.Dictionary<string,int> visibilityFirst=
                Counters(VisibilityFirstNames),visibilityOverlap=Slice(VisibilityFirstNames,9),
                visibilityOrdinal=Counters(VisibilityFirstNames),encodingFirst=Counters(EncodingFirstNames),
                encodingOverlap=Slice(EncodingFirstNames,6),encodingOrdinal=Counters(EncodingFirstNames),
                associatedOverlap=Slice(AssociationNames,AssociationNames.Length,true),
                specialOverlap=Slice(SpecialNames,SpecialNames.Length,true),
                fontUnknownOverlap=Counters(UnknownFontNames),
                roleEvents=Counters("BODY_CANDIDATE","FIELD_RESULT","LIST_PREFIX");

            private static void CountMask(int mask,string[] names,
                System.Collections.Generic.Dictionary<string,int> output)
            {
                Need(mask>=0 && mask<(1<<names.Length),"CAUSAL_MASK");
                for(int i=0;i<names.Length;i++)
                    if((mask&(1<<i))!=0)output[names[i].ToUpperInvariant()]++;
            }
            private static void First(string reason,int ordinal,
                System.Collections.Generic.Dictionary<string,int> counts,
                System.Collections.Generic.Dictionary<string,int> ordinals)
            {
                counts[reason]++;
                if(ordinals[reason]==0)ordinals[reason]=ordinal;
            }
            private static int Sum(System.Collections.Generic.Dictionary<string,int> rows)
            {
                int value=0;
                foreach(int item in rows.Values)value+=item;
                return value;
            }
            private static int RangeSum(System.Collections.Generic.Dictionary<string,int> rows,
                string[] names,int begin,int end)
            {
                int value=0;
                for(int i=begin;i<end;i++)value+=rows[names[i]];
                return value;
            }
            private static void Ordinals(System.Collections.Generic.Dictionary<string,int> first,
                System.Collections.Generic.Dictionary<string,int> ordinals,int count)
            {
                foreach(var row in first)
                {
                    int ordinal=ordinals[row.Key];
                    Need(ordinal>=0 && ordinal<=count && (ordinal!=0)==(row.Value!=0),
                        "CAUSAL_FIRST_ORDINAL_JOIN");
                }
            }
            private static void Overlap(System.Collections.Generic.Dictionary<string,int> rows,int count)
            {
                foreach(int value in rows.Values)Need(value>=0 && value<=count,"CAUSAL_OVERLAP_BOUND");
            }

            public void Observe(PropertyState state,string role,FontEntry selected,string p,string c,int ordinal)
            {
                Need(state.StyleUnknown==(state.CausalStyle!=0) && state.Special==(state.CausalSpecial!=0) &&
                    state.Association==(state.CausalAssociation!=0) &&
                    state.FontUnknown==(state.CausalFont!=null),"CAUSAL_STATE_JOIN");
                Need(state.CausalStyle>=0 && state.CausalStyle<4 && roleEvents.ContainsKey(role),
                    "CAUSAL_STYLE_MASK");
                bool[] vis={state.DirectHidden=="ON",p=="ON",c=="ON",state.DirectHidden=="UNRESOLVED",
                    p=="UNRESOLVED",c=="UNRESOLVED",(state.CausalStyle&1)!=0,
                    (state.CausalStyle&2)!=0,state.Special};
                string first=null;
                for(int i=0;i<vis.Length;i++)
                {
                    if(!vis[i])continue;
                    string reason=VisibilityFirstNames[i];
                    visibilityOverlap[reason]++;
                    if(first==null)first=reason;
                }
                First(first??VisibilityFirstNames[9],ordinal,visibilityFirst,visibilityOrdinal);
                bool[] enc={state.Association,state.Special,state.FontUnknown,selected==null,
                    selected!=null && !selected.Codepage.HasValue,selected!=null && selected.Theme};
                first=null;
                for(int i=0;i<enc.Length;i++)
                {
                    if(!enc[i])continue;
                    string reason=EncodingFirstNames[i];
                    encodingOverlap[reason]++;
                    if(first==null)first=reason;
                }
                if(first==null)
                {
                    Need(selected!=null && selected.Codepage.HasValue && !selected.Theme,"CAUSAL_CODEPAGE_JOIN");
                    first=state.FontOrigin=="DEFAULT"?"DEFAULT_DECLARED":
                        selected.Kind=="EXPLICIT"?"DIRECT_EXPLICIT":"DIRECT_CHARSET";
                }
                First(first,ordinal,encodingFirst,encodingOrdinal);
                CountMask(state.CausalAssociation,AssociationNames,associatedOverlap);
                CountMask(state.CausalSpecial,SpecialNames,specialOverlap);
                if(state.CausalFont!=null)
                {
                    Need(fontUnknownOverlap.ContainsKey(state.CausalFont),"CAUSAL_FONT_STATE");
                    fontUnknownOverlap[state.CausalFont]++;
                }
                roleEvents[role]++;
            }
            public System.Collections.Generic.Dictionary<string,object> Finish(
                System.Collections.Generic.Dictionary<string,int> visibility,
                System.Collections.Generic.Dictionary<string,int> encoding)
            {
                int count=visibility["candidate_content_events"];
                Need(count==encoding["candidate_content_events"] && count==Sum(roleEvents) &&
                    count==Sum(visibilityFirst) && count==Sum(encodingFirst),"CAUSAL_COMPLETE_EVENT_JOIN");
                Need(RangeSum(visibilityFirst,VisibilityFirstNames,0,3)==visibility["potential_hidden_events"] &&
                    RangeSum(visibilityFirst,VisibilityFirstNames,3,9)==visibility["unresolved_property_events"] &&
                    visibilityFirst["NO_TRACKED_HIDDEN_EVIDENCE"]==visibility["no_tracked_hidden_evidence_events"],
                    "CAUSAL_VISIBILITY_OLD_JOIN");
                Need(RangeSum(encodingFirst,EncodingFirstNames,0,2)==
                    encoding["associated_selection_unassessed_events"] &&
                    RangeSum(encodingFirst,EncodingFirstNames,2,6)==encoding["other_unresolved_cpg_events"] &&
                    encodingFirst["DEFAULT_DECLARED"]==encoding["default_declared_cpg_events"] &&
                    encodingFirst["DIRECT_EXPLICIT"]==encoding["direct_explicit_cpg_events"] &&
                    encodingFirst["DIRECT_CHARSET"]==encoding["direct_charset_cpg_events"],
                    "CAUSAL_ENCODING_OLD_JOIN");
                Ordinals(visibilityFirst,visibilityOrdinal,count);
                Ordinals(encodingFirst,encodingOrdinal,count);
                Overlap(visibilityOverlap,count);Overlap(encodingOverlap,count);
                Overlap(associatedOverlap,count);Overlap(specialOverlap,count);Overlap(fontUnknownOverlap,count);
                return new System.Collections.Generic.Dictionary<string,object>{
                    {"profile","ORIGINAL_CONSERVATIVE_STATE_CAUSES_ONLY"},{"candidate_events",count},
                    {"role_events",roleEvents},{"visibility_first",visibilityFirst},
                    {"visibility_first_ordinal",visibilityOrdinal},{"visibility_overlap",visibilityOverlap},
                    {"encoding_first",encodingFirst},{"encoding_first_ordinal",encodingOrdinal},
                    {"encoding_overlap",encodingOverlap},{"associated_overlap",associatedOverlap},
                    {"special_overlap",specialOverlap},{"unknown_font_state_overlap",fontUnknownOverlap},
                    {"visible_text_equivalence","UNASSESSED"},{"text_decoding","UNASSESSED"},
                    {"governing_terms","UNASSESSED"},{"raw_content_exported",false},{"successor","NO"}
                };
            }
        }

        private void ObserveState(FontGeometry fonts,StyleGeometry styles,ListGeometry lists,
            System.Collections.Generic.Dictionary<string,object> output)
        {
            int? deff,ansicpg;
            bool deffOk=One(frames[0],"deff",null,out deff),ansiOk=One(frames[0],"ansicpg",null,out ansicpg);
            fonts.Counts["direct_default_refs"]=Values(frames[0],"deff").Count;
            var defaults=ChildRoles(frames[0],"defchp");string defaultHidden="UNSPECIFIED";
            if(defaults.Count==1)
            {
                var values=Values(frames[defaults[0]],"v");
                if(values.Count==1 && (!values[0].HasValue || values[0]==0 || values[0]==1))
                    defaultHidden=values[0]==0?"OFF":"ON";
                else if(values.Count!=0)defaultHidden="UNRESOLVED";
            }
            else if(defaults.Count>1)defaultHidden="UNRESOLVED";
            StyleEntry defaultStyle;
            bool defaultStyleKnown=styles.Entries.TryGetValue(0,out defaultStyle) && defaultStyle.Kind=="s";
            var initial=new PropertyState{
                Font=deffOk?deff:null,FontOrigin="DEFAULT",FontUnknown=!deffOk,Uc=1,
                DirectHidden=defaultHidden,PStyle=defaultStyleKnown?(int?)0:null,PStyleUnresolved=!defaultStyleKnown,
                CausalFont=deffOk?null:"DEFAULT_DECLARATION"
            };
            var stackState=new System.Collections.Generic.List<PropertyState>();
            CausalCounts causes=causalEnabled?new CausalCounts():null;
            var visibility=Counters("candidate_content_events","potential_hidden_events","unresolved_property_events",
                "no_tracked_hidden_evidence_events","direct_hidden_controls","hidden_web_revision_controls",
                "character_resets","paragraph_resets");
            var encoding=Counters("candidate_content_events","direct_explicit_cpg_events","direct_charset_cpg_events",
                "default_declared_cpg_events","associated_selection_unassessed_events","other_unresolved_cpg_events",
                "uc_controls","unicode_controls","unicode_with_bounded_uc","unicode_with_unknown_uc",
                "unicode_invalid_value");
            foreach(PropertyToken token in events)
            {
                if(token.Group<0)continue;
                if(token.Kind==1)
                {
                    stackState.Add(stackState.Count==0?initial.Copy():stackState[stackState.Count-1].Copy());
                    continue;
                }
                Need(stackState.Count>0,"PROPERTY_STATE_STACK");
                if(token.Kind==2){stackState.RemoveAt(stackState.Count-1);continue;}
                if(!CandidateRoles.Contains(frames[token.Group].Role))continue;
                PropertyState state=stackState[stackState.Count-1];string name=token.Name;int? value=token.Value;
                if(token.Kind==4)
                {
                    if(!Known.Contains(name)){state.StyleUnknown=true;state.CausalStyle|=1;}
                    if(name=="plain")
                    {
                        state.Font=deffOk?deff:null;state.FontOrigin="DEFAULT";state.Association=false;
                        state.FontUnknown=!deffOk;state.DirectHidden=defaultHidden;state.CStyle=null;
                        state.CStyleUnresolved=false;visibility["character_resets"]++;
                        state.CausalAssociation=0;state.CausalFont=deffOk?null:"DEFAULT_DECLARATION";
                    }
                    else if(name=="pard")
                    {
                        state.PStyle=defaultStyleKnown?(int?)0:null;state.PStyleUnresolved=!defaultStyleKnown;
                        state.FontUnknown=true;state.Ls=null;visibility["paragraph_resets"]++;
                        state.CausalFont="PARAGRAPH_RESET";
                    }
                    else if(StyleNames.Contains(name))
                    {
                        styles.Counts["style_refs"]++;StyleEntry found;
                        bool good=value.HasValue && styles.Entries.TryGetValue(value.Value,out found) &&
                            found.Kind==name;
                        if(!good)styles.Counts["unresolved_refs"]++;
                        if(name=="s")
                        {
                            state.PStyle=good?value:null;state.PStyleUnresolved=!good;state.FontUnknown=true;
                            state.CausalFont="STYLE_SELECTION";
                        }
                        else if(name=="cs")
                        {
                            state.CStyle=good?value:null;state.CStyleUnresolved=!good;state.FontUnknown=true;
                            state.CausalFont="STYLE_SELECTION";
                        }
                        else {state.StyleUnknown=true;state.CausalStyle|=2;}
                    }
                    else if(name=="v")
                    {
                        visibility["direct_hidden_controls"]++;
                        state.DirectHidden=!value.HasValue || value==1?"ON":value==0?"OFF":"UNRESOLVED";
                    }
                    else if(HiddenSpecial.Contains(name))
                    {
                        visibility["hidden_web_revision_controls"]++;state.Special=true;
                        state.CausalSpecial|=Bit(SpecialNames,name);
                    }
                    else if(name=="f")
                    {
                        fonts.Counts["direct_refs"]++;
                        bool good=value.HasValue && fonts.Entries.ContainsKey(value.Value);
                        if(!good)fonts.Counts["unresolved_refs"]++;
                        state.Font=value;state.FontOrigin="DIRECT";state.FontUnknown=!good;
                        state.CausalFont=good?null:"DIRECT_REF";
                    }
                    else if(name=="af")
                    {
                        fonts.Counts["associated_refs"]++;
                        if(!value.HasValue || !fonts.Entries.ContainsKey(value.Value))fonts.Counts["unresolved_refs"]++;
                        state.Association=true;state.CausalAssociation|=Bit(AssociationNames,name);
                    }
                    else if(Associated.Contains(name))
                    {
                        state.Association=true;state.CausalAssociation|=Bit(AssociationNames,name);
                    }
                    else if(name=="uc")
                    {
                        encoding["uc_controls"]++;state.Uc=value.HasValue && value>=0 && value<=32?value:null;
                    }
                    else if(name=="ls")
                    {
                        lists.Counts["ls_refs"]++;
                        if(value==0){lists.Counts["no_list_ls_refs"]++;state.Ls=null;}
                        else
                        {
                            bool good=value.HasValue && lists.Overrides.ContainsKey(value.Value);
                            if(!good)lists.Counts["unresolved_ls_refs"]++;
                            state.Ls=good?value:null;
                        }
                    }
                    else if(name=="ilvl")
                    {
                        lists.Counts["ilvl_refs"]++;int levelCount;
                        if(!state.Ls.HasValue || !lists.Overrides.TryGetValue(state.Ls.Value,out levelCount) ||
                            !value.HasValue || value.Value<0 || value.Value>=levelCount)
                            lists.Counts["unresolved_ilvl_refs"]++;
                    }
                    if(name=="u")
                    {
                        encoding["unicode_controls"]++;
                        encoding[state.Uc.HasValue?"unicode_with_bounded_uc":"unicode_with_unknown_uc"]++;
                        if(!value.HasValue || value.Value<-32768 || value.Value>32767)
                            encoding["unicode_invalid_value"]++;
                    }
                }
                if(!ContentToken(token))continue;
                visibility["candidate_content_events"]++;
                string p=Hide(styles,state.PStyle,state.PStyleUnresolved);
                string c=Hide(styles,state.CStyle,state.CStyleUnresolved);
                if(state.DirectHidden=="ON" || p=="ON" || c=="ON")visibility["potential_hidden_events"]++;
                else if(state.DirectHidden=="UNRESOLVED" || p=="UNRESOLVED" || c=="UNRESOLVED" ||
                    state.StyleUnknown || state.Special)visibility["unresolved_property_events"]++;
                else visibility["no_tracked_hidden_evidence_events"]++;
                encoding["candidate_content_events"]++;FontEntry selected;
                if(causes!=null)
                {
                    FontEntry causalSelected=null;
                    if(state.Font.HasValue)fonts.Entries.TryGetValue(state.Font.Value,out causalSelected);
                    causes.Observe(state,frames[token.Group].Role,causalSelected,p,c,
                        visibility["candidate_content_events"]);
                }
                if(state.Association || state.Special)encoding["associated_selection_unassessed_events"]++;
                else if(state.FontUnknown || !state.Font.HasValue ||
                    !fonts.Entries.TryGetValue(state.Font.Value,out selected) || !selected.Codepage.HasValue ||
                    selected.Theme)encoding["other_unresolved_cpg_events"]++;
                else if(state.FontOrigin=="DEFAULT")encoding["default_declared_cpg_events"]++;
                else encoding[selected.Kind=="EXPLICIT"?"direct_explicit_cpg_events":"direct_charset_cpg_events"]++;
            }
            Need(stackState.Count==0 && visibility["candidate_content_events"]==
                visibility["potential_hidden_events"]+visibility["unresolved_property_events"]+
                visibility["no_tracked_hidden_evidence_events"] && encoding["candidate_content_events"]==
                encoding["direct_explicit_cpg_events"]+encoding["direct_charset_cpg_events"]+
                encoding["default_declared_cpg_events"]+encoding["associated_selection_unassessed_events"]+
                encoding["other_unresolved_cpg_events"],"PROPERTY_COMPLETE_STATE_JOIN");
            var encodingOutput=new System.Collections.Generic.Dictionary<string,object>(System.StringComparer.Ordinal);
            foreach(var pair in encoding)encodingOutput.Add(pair.Key,pair.Value);
            encodingOutput.Add("header_ansi_cpg_declared",ansiOk && ansicpg.HasValue && ansicpg>=1 && ansicpg<=65535);
            output.Add("visibility_properties",visibility);output.Add("encoding_properties",encodingOutput);
            if(causes!=null)CausalReceipt=causes.Finish(visibility,encoding);
        }

        public System.Collections.Generic.Dictionary<string,object> Partition(
            int inputBytes,int lexTokens,int lexGroups,int lexStars,int lexText,int lexHex,
            int lexSymbols,int lexBinary,int lexUnknown)
        {
            int stars=0;
            foreach(PropertyFrame frame in frames)if(frame.Star)stars++;
            Need(stack.Count==0 && covered==inputBytes && frames.Count==lexGroups &&
                events.Count==lexTokens && stars==lexStars,"PROPERTY_COMPLETE_TOKEN_GROUP_JOIN");
            Classify();
            var tally=new System.Collections.Generic.Dictionary<string,RoleCount>(System.StringComparer.Ordinal);
            foreach(string role in RoleNames)tally.Add(role,new RoleCount());
            foreach(PropertyFrame frame in frames)tally[frame.Role].Groups++;
            int trailing=0;
            foreach(PropertyToken token in events)
            {
                if(token.Group<0){Need(token.Kind==3,"PROPERTY_TRAILING_LAYOUT");trailing++;continue;}
                RoleCount count=tally[frames[token.Group].Role];count.Tokens++;
                if(token.Kind==7){count.TextTokens++;count.TextBytes+=token.Extent;}
                else if(token.Kind==6)count.Hex++;
                else if(token.Kind==5 && token.Name!="STAR")count.Symbols++;
                else if(token.Kind==8){count.BinaryTokens++;count.BinaryBytes+=token.Extent;}
                else if(token.Kind==4 && TextWords.Contains(token.Name))count.TextWords++;
            }
            int groups=0,tokens=0,text=0,hex=0,symbols=0,binary=0;
            var rows=new System.Collections.Generic.Dictionary<string,object>(System.StringComparer.Ordinal);
            foreach(string role in RoleNames)
            {
                RoleCount row=tally[role];groups+=row.Groups;tokens+=row.Tokens;text+=row.TextBytes;
                hex+=row.Hex;symbols+=row.Symbols;binary+=row.BinaryBytes;rows.Add(role,row.Receipt());
            }
            Need(groups==lexGroups && tokens+trailing==lexTokens && text==lexText &&
                hex==lexHex && symbols==lexSymbols && binary==lexBinary,"PROPERTY_COMPLETE_ROLE_JOIN");
            var fonts=Fonts();var styles=Styles();var lists=Lists();var fields=FieldProperties();
            var output=new System.Collections.Generic.Dictionary<string,object>{
                {"profile","BOUNDED_SEMANTIC_PROPERTY_CENSUS_ONLY"},{"role_counts",rows},
                {"trailing_layout_tokens",trailing},{"starred_groups_retained",stars},
                {"complete_token_extent",true},{"unknown_control_names_unassessed",lexUnknown},
                {"field_instruction_or_label_interpretation","UNASSESSED"},
                {"text_decoding_and_unicode_fallback","UNASSESSED"},
                {"visible_text_equivalence","UNASSESSED"},{"governing_terms","UNASSESSED"},
                {"raw_content_exported",false},{"successor","NO"},
                {"fonts",fonts.Counts},{"styles",styles.Counts},{"fields",fields},{"lists",lists.Counts}
            };
            ObserveState(fonts,styles,lists,output);
            return output;
        }
    }

    private sealed class Engine : System.IDisposable
    {
        private readonly byte[] body;
        private readonly int depthCap,tokenCap,distinctCap;
        private readonly byte[] groupState;
        private readonly ContextScope context;
        private readonly PropertyScope propertyScope;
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

        public Engine(byte[] bytes,int depthLimit,int tokenLimit,int distinctLimit,ContextScope scope=null,
            PropertyScope properties=null)
        {
            body=bytes; depthCap=depthLimit; tokenCap=tokenLimit; distinctCap=distinctLimit;
            groupState=new byte[depthCap];context=scope;propertyScope=properties;
        }
        public void Dispose() { shape.Dispose(); }

        private void Store32(int offset,int value)
        {
            for(int i=0;i<4;i++) record[offset+i]=(byte)((value>>(8*i))&255);
        }
        private void Emit(int kind,int flags,int begin,int end,int aux,string wordDigest,bool unicodeWord=false,
            string propertyWord=null,int? propertyValue=null)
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
            if(propertyScope!=null)propertyScope.Token(kind,flags,begin,end,body.Length,depth,
                propertyWord,propertyValue);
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
            Emit(4,flags,begin,cursor,0,controls[name].Digest,name=="u",name,hasParameter?(int?)value:null);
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
            if(propertyScope!=null)
            {
                result.Add("properties",propertyScope.Partition(
                    body.Length,tokens,groups,starredGroups,textBytes,hexEscapes,symbols,binaryBytes,unknown));
                if(propertyScope.CausalReceipt!=null)result.Add("causes",propertyScope.CausalReceipt);
            }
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

    public static System.Collections.Generic.Dictionary<string,object> ScanProperties(
        byte[] body,int depthCap,int tokenCap,int distinctCap)
    {
        if(depthCap<1 || depthCap>DepthLimit || tokenCap<1 || tokenCap>TokenLimit ||
            distinctCap<1 || distinctCap>DistinctLimit)
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"predicate","FIXED_CAPS"},{"extentScope","UNASSESSED"},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        using(var engine=new Engine(body,depthCap,tokenCap,distinctCap,null,new PropertyScope()))
        {
            try{return engine.Run();}
            catch(Hold failure){return engine.Failure(failure.Predicate);}
            catch(System.Exception){return engine.Failure("INTERNAL_HOLD");}
        }
    }

    public static System.Collections.Generic.Dictionary<string,object> ScanPropertyCauses(
        byte[] body,int depthCap,int tokenCap,int distinctCap)
    {
        if(depthCap<1 || depthCap>DepthLimit || tokenCap<1 || tokenCap>TokenLimit ||
            distinctCap<1 || distinctCap>DistinctLimit)
            return new System.Collections.Generic.Dictionary<string,object>{
                {"accepted",false},{"predicate","FIXED_CAPS"},{"extentScope","UNASSESSED"},
                {"textInterpretation","UNASSESSED"},{"governingTerms","UNASSESSED"}
            };
        using(var engine=new Engine(body,depthCap,tokenCap,distinctCap,null,new PropertyScope(true)))
        {
            try{return engine.Run();}
            catch(Hold failure){return engine.Failure(failure.Predicate);}
            catch(System.Exception){return engine.Failure("INTERNAL_HOLD");}
        }
    }

    private static System.Collections.Generic.Dictionary<string,object> PropertyOf(
        System.Collections.Generic.Dictionary<string,object> got)
    {
        Need(got.ContainsKey("properties") && (bool)got["accepted"] &&
            (string)got["extentScope"]=="COMPLETE_LEXICAL_ONLY","PROPERTY_SYNTHETIC_SCOPE");
        return (System.Collections.Generic.Dictionary<string,object>)got["properties"];
    }
    private static int Metric(System.Collections.Generic.Dictionary<string,object> root,params string[] path)
    {
        object node=root;
        foreach(string role in path)
        {
            var map=node as System.Collections.IDictionary;
            Need(map!=null && map.Contains(role),"PROPERTY_METRIC_PATH");
            node=map[role];
        }
        Need(node is int,"PROPERTY_METRIC_TYPE");
        return (int)node;
    }
    private static void CanonicalProperty(System.Text.StringBuilder output,object value,int depth)
    {
        Need(depth<=8 && output.Length<=8192,"PROPERTY_GOLDEN_BOUND");
        if(value is System.Collections.IDictionary)
        {
            var map=(System.Collections.IDictionary)value;
            var keys=new string[map.Count];int cursor=0;
            foreach(object key in map.Keys)
            {
                Need(key is string,"PROPERTY_GOLDEN_KEY");keys[cursor++]=(string)key;
            }
            System.Array.Sort(keys,System.StringComparer.Ordinal);output.Append('{');
            bool first=true;
            foreach(string key in keys)
            {
                if(!first)output.Append(',');first=false;
                CanonicalProperty(output,key,depth+1);output.Append(':');
                CanonicalProperty(output,map[key],depth+1);
            }
            output.Append('}');
        }
        else if(value is string)
        {
            string word=(string)value;output.Append('"');
            Need(word.Length<=128,"PROPERTY_GOLDEN_STRING");
            foreach(char c in word)
            {
                Need(c>='a' && c<='z' || c>='A' && c<='Z' || c>='0' && c<='9' ||
                    c=='_' || c=='/' || c=='-',"PROPERTY_GOLDEN_STRING");
                output.Append(c);
            }
            output.Append('"');
        }
        else if(value is int)output.Append(((int)value).ToString(System.Globalization.CultureInfo.InvariantCulture));
        else if(value is bool)output.Append((bool)value?"true":"false");
        else throw new Hold("PROPERTY_GOLDEN_TYPE");
        Need(output.Length<=8192,"PROPERTY_GOLDEN_EXTENT");
    }
    private static string PropertyDigest(System.Collections.Generic.Dictionary<string,object> property)
    {
        var builder=new System.Text.StringBuilder();
        CanonicalProperty(builder,property,0);
        return Digest(Ascii(builder.ToString())).ToLowerInvariant();
    }
    private static System.Collections.Generic.Dictionary<string,object> PropertyFixture(
        byte[] body,System.Collections.Generic.List<string> hashes)
    {
        var got=ScanProperties(body,DepthLimit,TokenLimit,DistinctLimit);
        var property=PropertyOf(got);var old=Scan(body,DepthLimit,TokenLimit,DistinctLimit);
        foreach(string key in new string[]{"inputBytes","coveredBytes","cursorBytes","tokens","groups","maxDepth",
            "layoutBytes","textBytes","rawHighBytes","hexEscapes","controlSymbols","unknownControlSymbols",
            "starredGroups","binaryBytes","binaryControls","distinctControls","unknownControls","shapeSha256"})
            Need(System.Object.Equals(got[key],old[key]),"PROPERTY_SYNTHETIC_OLD_LEXICAL");
        Need((bool)property["complete_token_extent"] && !(bool)property["raw_content_exported"] &&
            (string)property["visible_text_equivalence"]=="UNASSESSED" &&
            (string)property["governing_terms"]=="UNASSESSED" &&
            System.Object.Equals(property["starred_groups_retained"],got["starredGroups"]),
            "PROPERTY_SYNTHETIC_SCOPE");
        hashes.Add(PropertyDigest(property));return property;
    }
    public static System.Collections.Generic.Dictionary<string,object> RunPropertyControls()
    {
        var hashes=new System.Collections.Generic.List<string>();
        System.Collections.Generic.Dictionary<string,object> p;
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317d"
            ),hashes);
        Need(Metric(p,"role_counts","BODY_CANDIDATE","groups")==1 &&
            Metric(p,"visibility_properties","candidate_content_events")==0,
            "SYNTHETIC_PROPERTY_MINIMAL");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c64656666305c616e7369637067313235327b5c666f6e7474626c7b5c66305c66"+
            "636861727365743020466f6e7420413b7d7b5c66315c66636861727365743136315c6370673132"+
            "353120466f6e7420423b7d7d7b5c7374796c6573686565747b5c733020426173653b7d7d785c66"+
            "3020797b5c6631207a7d7d"
            ),hashes);
        Need(Metric(p,"fonts","definitions")==Metric(p,"fonts","valid_unique") &&
            Metric(p,"fonts","valid_unique")==2 &&
            Metric(p,"fonts","explicit_cpg")==Metric(p,"fonts","charset_cpg") &&
            Metric(p,"fonts","charset_cpg")==1 &&
            Metric(p,"encoding_properties","default_declared_cpg_events")==1 &&
            Metric(p,"encoding_properties","direct_charset_cpg_events")==1 &&
            Metric(p,"encoding_properties","direct_explicit_cpg_events")==1,
            "SYNTHETIC_PROPERTY_FONT_CPG");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020413b7d"+
            "7b5c66305c6370673132353120423b7d7d5c663020787d"
            ),hashes);
        Need(Metric(p,"fonts","duplicate_ids")==1 &&
            Metric(p,"fonts","valid_unique")==0 &&
            Metric(p,"fonts","unresolved_refs")==1 &&
            Metric(p,"encoding_properties","other_unresolved_cpg_events")==1,
            "SYNTHETIC_PROPERTY_DUP_FONT");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020413b7d"+
            "7d5c686963685c6166305c6c6f63685c663020787d"
            ),hashes);
        Need(Metric(p,"fonts","associated_refs")==1 &&
            Metric(p,"fonts","unresolved_refs")==0 &&
            Metric(p,"encoding_properties","associated_selection_unassessed_events")==1,
            "SYNTHETIC_PROPERTY_ASSOCIATED");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7b5c73315c7362617365"+
            "646f6e305c762048696464656e3b7d7b5c2a5c6373325c7362617365646f6e315c763020436c65"+
            "61723b7d7d5c733120787b5c63733220797d5c70617264207a7d"
            ),hashes);
        Need(Metric(p,"styles","valid_unique")==Metric(p,"styles","resolved_base_chains") &&
            Metric(p,"styles","resolved_base_chains")==3 &&
            Metric(p,"styles","hidden_chain_on")==Metric(p,"styles","hidden_chain_off") &&
            Metric(p,"styles","hidden_chain_off")==1 &&
            Metric(p,"styles","hidden_chain_unspecified")==1 &&
            Metric(p,"visibility_properties","potential_hidden_events")==2 &&
            Metric(p,"visibility_properties","no_tracked_hidden_evidence_events")==1,
            "SYNTHETIC_PROPERTY_STYLE_INHERITANCE");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c7620787b5c763020"+
            "797d7a5c706c61696e20777d"
            ),hashes);
        Need(Metric(p,"visibility_properties","direct_hidden_controls")==2 &&
            Metric(p,"visibility_properties","character_resets")==1 &&
            Metric(p,"visibility_properties","potential_hidden_events")==2 &&
            Metric(p,"visibility_properties","no_tracked_hidden_evidence_events")==2,
            "SYNTHETIC_PROPERTY_HIDDEN_GROUP_RESET");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c7374796c6573686565747b5c73305c7362617365646f6e3120426173653b7d"+
            "7b5c73315c7362617365646f6e3020416c7465726e6174653b7d7d5c733120787d"
            ),hashes);
        Need(Metric(p,"styles","cycle_chains")==Metric(p,"styles","unresolved_base_chains") &&
            Metric(p,"styles","unresolved_base_chains")==2 &&
            Metric(p,"visibility_properties","unresolved_property_events")==1,
            "SYNTHETIC_PROPERTY_STYLE_CYCLE");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7b5c7330204475706c69"+
            "636174653b7d7d5c733020787d"
            ),hashes);
        Need(Metric(p,"styles","duplicate_ids")==1 &&
            Metric(p,"styles","valid_unique")==0 &&
            Metric(p,"styles","unresolved_refs")==1 &&
            Metric(p,"visibility_properties","unresolved_property_events")==1,
            "SYNTHETIC_PROPERTY_STYLE_DUPLICATE");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c756e6b6e6f776e20615c7b7d627d"
            ),hashes);
        Need(Metric(p,"starred_groups_retained")==1 &&
            Metric(p,"role_counts","STARRED_UNASSESSED","raw_text_tokens")==1 &&
            Metric(p,"role_counts","STARRED_UNASSESSED","symbol_tokens")==1,
            "SYNTHETIC_PROPERTY_UNKNOWN_STAR");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c6669656c647b5c2a5c666c64696e737420696e737472756374696f6e7b5c2a"+
            "5c646174616669656c64207061796c6f61647d7d7b5c666c6472736c7420726573756c747d7d7d"
            ),hashes);
        Need(Metric(p,"fields","fields")==Metric(p,"fields","matched_instruction_result_pairs") &&
            Metric(p,"fields","matched_instruction_result_pairs")==1 &&
            Metric(p,"fields","payloads_under_instruction")==1 &&
            Metric(p,"fields","orphan_payloads")==0 &&
            Metric(p,"role_counts","FIELD_PAYLOAD","raw_text_tokens")==1,
            "SYNTHETIC_PROPERTY_FIELD_PAIR_PAYLOAD");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c6669656c647b5c2a5c666c64696e737420696e737472756374696f6e7d7b5c"+
            "666c6472736c742072317d7b5c666c6472736c742072327d7d7b5c2a5c646174616669656c6420"+
            "6f727068616e7d7d"
            ),hashes);
        Need(Metric(p,"fields","unresolved_pairs")==1 &&
            Metric(p,"fields","matched_instruction_result_pairs")==0 &&
            Metric(p,"fields","standalone_instruction_or_result")==3 &&
            Metric(p,"fields","orphan_payloads")==1,
            "SYNTHETIC_PROPERTY_FIELD_AMBIGUITY");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473"+
            "696d706c65317b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c"+
            "6e756d6265727320793b7d7d7d7d7b5c2a5c6c6973746f766572726964657461626c657b5c6c69"+
            "73746f766572726964655c6c6973746964315c6c6973746f76657272696465636f756e74305c6c"+
            "73317d7d5c6c73315c696c766c307b5c6c6973747465787420707d787d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_definitions")==Metric(p,"lists","valid_unique_overrides") &&
            Metric(p,"lists","valid_unique_overrides")==1 &&
            Metric(p,"lists","levels")==Metric(p,"lists","paired_level_text_numbers") &&
            Metric(p,"lists","paired_level_text_numbers")==Metric(p,"lists","prefix_groups") &&
            Metric(p,"lists","prefix_groups")==1 &&
            Metric(p,"lists","unresolved_ls_refs")==Metric(p,"lists","unresolved_ilvl_refs") &&
            Metric(p,"lists","unresolved_ilvl_refs")==0,
            "SYNTHETIC_PROPERTY_LIST_JOIN");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473"+
            "696d706c65317b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7d7d7d7b5c2a5c"+
            "6c6973746f766572726964657461626c657b5c6c6973746f766572726964655c6c697374696432"+
            "5c6c6973746f76657272696465636f756e74305c6c73317d7d5c6c73315c696c766c3720787d"
            ),hashes);
        Need(Metric(p,"lists","unresolved_level_pairs")==Metric(p,"lists","ambiguous_overrides") &&
            Metric(p,"lists","ambiguous_overrides")==1 &&
            Metric(p,"lists","unresolved_ls_refs")==Metric(p,"lists","unresolved_ilvl_refs") &&
            Metric(p,"lists","unresolved_ilvl_refs")==1,
            "SYNTHETIC_PROPERTY_LIST_AMBIGUITY");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964317b5c6c697374"+
            "6c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d"+
            "7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d626572"+
            "7320793b7d7d7d7d7d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_definitions")==0 &&
            Metric(p,"lists","ambiguous_definitions")==1,
            "SYNTHETIC_PROPERTY_LIST_TWO_LEVEL_REFUSAL");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c69737469642d355c6c697374"+
            "73696d706c65317b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c657665"+
            "6c6e756d6265727320793b7d7d7d7d7d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_definitions")==0 &&
            Metric(p,"lists","ambiguous_definitions")==1,
            "SYNTHETIC_PROPERTY_LIST_RESERVED_ID");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473"+
            "696d706c65315c6c6973746879627269647b5c6c6973746c6576656c7b5c6c6576656c74657874"+
            "20783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_definitions")==0 &&
            Metric(p,"lists","ambiguous_definitions")==1,
            "SYNTHETIC_PROPERTY_LIST_CONFLICT");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964317b5c6c697374"+
            "6c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d"+
            "7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d626572"+
            "7320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c"+
            "6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b"+
            "5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c746578"+
            "7420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c65"+
            "76656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576"+
            "656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c"+
            "6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d626572732079"+
            "3b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d"+
            "6265727320793b7d7d7d7d7d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_definitions")==1 &&
            Metric(p,"lists","levels")==9 &&
            Metric(p,"lists","paired_level_text_numbers")==9,
            "SYNTHETIC_PROPERTY_LIST_DEFAULT_NINE");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473"+
            "696d706c65317b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c"+
            "6e756d6265727320793b7d7d7d7d7b5c2a5c6c6973746f766572726964657461626c657b5c6c69"+
            "73746f766572726964655c6c6973746964315c6c6973746f76657272696465636f756e74305c6c"+
            "73323030317d7d5c6c733230303120787d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_overrides")==0 &&
            Metric(p,"lists","ambiguous_overrides")==1 &&
            Metric(p,"lists","unresolved_ls_refs")==1,
            "SYNTHETIC_PROPERTY_LIST_OVERRIDE_2001");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473"+
            "696d706c65317b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c"+
            "6e756d6265727320793b7d7d7d7d7b5c2a5c6c6973746f766572726964657461626c657b5c6c69"+
            "73746f766572726964655c6c6973746964315c6c6973746f76657272696465636f756e74305c6c"+
            "73323030307d7d5c6c73323030305c696c766c3020785c6c733020797d"
            ),hashes);
        Need(Metric(p,"lists","valid_unique_overrides")==1 &&
            Metric(p,"lists","unresolved_ls_refs")==0 &&
            Metric(p,"lists","no_list_ls_refs")==1 &&
            Metric(p,"lists","unresolved_ilvl_refs")==0,
            "SYNTHETIC_PROPERTY_LIST_OVERRIDE_2000_NO_LIST");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c7563315c753934353f7b5c7563325c753934363f3f7d5c753934373f7d"
            ),hashes);
        Need(Metric(p,"encoding_properties","uc_controls")==2 &&
            Metric(p,"encoding_properties","unicode_controls")==
                Metric(p,"encoding_properties","unicode_with_bounded_uc") &&
            Metric(p,"encoding_properties","unicode_with_bounded_uc")==3 &&
            Metric(p,"encoding_properties","unicode_invalid_value")==0,
            "SYNTHETIC_PROPERTY_UC_SCOPE");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c75632d315c7533323736383f7d"
            ),hashes);
        Need(Metric(p,"encoding_properties","unicode_with_unknown_uc")==1 &&
            Metric(p,"encoding_properties","unicode_invalid_value")==1,
            "SYNTHETIC_PROPERTY_UC_UNRESOLVED");
        p=PropertyFixture(System.Convert.FromHexString(
            "7b5c727466315c62696e3420007b7dff7d"
            ),hashes);
        Need(Metric(p,"role_counts","BODY_CANDIDATE","binary_tokens")==1 &&
            Metric(p,"role_counts","BODY_CANDIDATE","binary_bytes")==4,
            "SYNTHETIC_PROPERTY_BINARY_RETAINED");
        var many=new System.Text.StringBuilder("{\\rtf1");
        for(int i=0;i<8192;i++)many.Append("{}");many.Append('}');
        var bound=ScanProperties(Ascii(many.ToString()),DepthLimit,TokenLimit,DistinctLimit);
        Need(!(bool)bound["accepted"] && (string)bound["predicate"]=="PROPERTY_GROUP_BOUND" &&
            !bound.ContainsKey("properties"),"SYNTHETIC_PROPERTY_GROUP_BOUND");
        Need(hashes.Count==22,"SYNTHETIC_PROPERTY_TOTAL");
        return new System.Collections.Generic.Dictionary<string,object>{
            {"property_census_fixtures",hashes.Count},{"property_bound_refusal",1},
            {"property_fixture_sha256s",hashes.ToArray()},{"actualVendorBytesUsed",false}
        };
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

    public static System.Collections.Generic.Dictionary<string,object> RunCausalControls()
    {
        // Exactly the previous 22 authored Python golden fixtures and the
        // seven new directed first-cause and overlap fixtures, in order.
        string[] fixtures={
            "7b5c727466317d",
            "7b5c727466315c64656666305c616e7369637067313235327b5c666f6e7474626c7b5c66305c66636861727365743020" +
            "466f6e7420413b7d7b5c66315c66636861727365743136315c6370673132353120466f6e7420423b7d7d7b5c7374796c" +
            "6573686565747b5c733020426173653b7d7d785c663020797b5c6631207a7d7d",
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020413b7d7b5c66305c63706731" +
            "32353120423b7d7d5c663020787d",
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020413b7d7d5c686963685c6166" +
            "305c6c6f63685c663020787d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7b5c73315c7362617365646f6e305c76204869" +
            "6464656e3b7d7b5c2a5c6373325c7362617365646f6e315c763020436c6561723b7d7d5c733120787b5c63733220797d" +
            "5c70617264207a7d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c7620787b5c763020797d7a5c706c61696e" +
            "20777d",
            "7b5c727466317b5c7374796c6573686565747b5c73305c7362617365646f6e3120426173653b7d7b5c73315c73626173" +
            "65646f6e3020416c7465726e6174653b7d7d5c733120787d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7b5c7330204475706c69636174653b7d7d5c73" +
            "3020787d",
            "7b5c727466317b5c2a5c756e6b6e6f776e20615c7b7d627d",
            "7b5c727466317b5c6669656c647b5c2a5c666c64696e737420696e737472756374696f6e7b5c2a5c646174616669656c" +
            "64207061796c6f61647d7d7b5c666c6472736c7420726573756c747d7d7d",
            "7b5c727466317b5c6669656c647b5c2a5c666c64696e737420696e737472756374696f6e7d7b5c666c6472736c742072" +
            "317d7b5c666c6472736c742072327d7d7b5c2a5c646174616669656c64206f727068616e7d7d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473696d706c65317b5c6c" +
            "6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7b5c2a5c" +
            "6c6973746f766572726964657461626c657b5c6c6973746f766572726964655c6c6973746964315c6c6973746f766572" +
            "72696465636f756e74305c6c73317d7d5c6c73315c696c766c307b5c6c6973747465787420707d787d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473696d706c65317b5c6c" +
            "6973746c6576656c7b5c6c6576656c7465787420783b7d7d7d7d7b5c2a5c6c6973746f766572726964657461626c657b" +
            "5c6c6973746f766572726964655c6c6973746964325c6c6973746f76657272696465636f756e74305c6c73317d7d5c6c" +
            "73315c696c766c3720787d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964317b5c6c6973746c6576656c7b5c6c65" +
            "76656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c" +
            "7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c69737469642d355c6c69737473696d706c65317b5c" +
            "6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473696d706c65315c6c69" +
            "73746879627269647b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d62657273" +
            "20793b7d7d7d7d7d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964317b5c6c6973746c6576656c7b5c6c65" +
            "76656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c" +
            "7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c746578" +
            "7420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c746578742078" +
            "3b7d7b5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b" +
            "5c6c6576656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c65" +
            "76656c6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c" +
            "6e756d6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d" +
            "6265727320793b7d7d7b5c6c6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d626572" +
            "7320793b7d7d7d7d7d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473696d706c65317b5c6c" +
            "6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7b5c2a5c" +
            "6c6973746f766572726964657461626c657b5c6c6973746f766572726964655c6c6973746964315c6c6973746f766572" +
            "72696465636f756e74305c6c73323030317d7d5c6c733230303120787d",
            "7b5c727466317b5c2a5c6c6973747461626c657b5c6c6973745c6c6973746964315c6c69737473696d706c65317b5c6c" +
            "6973746c6576656c7b5c6c6576656c7465787420783b7d7b5c6c6576656c6e756d6265727320793b7d7d7d7d7b5c2a5c" +
            "6c6973746f766572726964657461626c657b5c6c6973746f766572726964655c6c6973746964315c6c6973746f766572" +
            "72696465636f756e74305c6c73323030307d7d5c6c73323030305c696c766c3020785c6c733020797d",
            "7b5c727466315c7563315c753934353f7b5c7563325c753934363f3f7d5c753934373f7d",
            "7b5c727466315c75632d315c7533323736383f7d",
            "7b5c727466315c62696e3420007b7dff7d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c7620787b5c763020797d7a5c706c61696e" +
            "20777d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c466f6f20787b5c64733120797d7a7d",
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020466f6e743b7d7d7b5c737479" +
            "6c6573686565747b5c733020426173653b7d7d5c686963685c61663020787b5c6462636820797d5c706c61696e207a7d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c64656c6574656420787b5c726576697365" +
            "6420797d5c706c61696e207a7d",
            "7b5c727466315c64656666307b5c666f6e7474626c7b5c66305c66636861727365743020466f6e743b7d7d7b5c737479" +
            "6c6573686565747b5c733020426173653b7d7d5c7061726420785c733020795c663939207a5c663020777d",
            "7b5c727466315c64656666305c64656666317b5c666f6e7474626c7b5c66305c66636861727365743020466f6e743b7d" +
            "7d787d",
            "7b5c727466317b5c7374796c6573686565747b5c733020426173653b7d7d5c466f6f5c64656c6574656420787d",
        };
        var hashes=new System.Collections.Generic.List<string>();
        Need(fixtures.Length==29,"CAUSAL_FIXTURE_ROSTER");
        for(int i=0;i<fixtures.Length;i++)
        {
            byte[] body=System.Convert.FromHexString(fixtures[i]);
            var baseline=ScanProperties(body,DepthLimit,TokenLimit,DistinctLimit);
            var current=ScanPropertyCauses(body,DepthLimit,TokenLimit,DistinctLimit);
            var ordinary=PropertyOf(baseline);
            var updated=PropertyOf(current);
            Need(!baseline.ContainsKey("causes") && current.ContainsKey("causes") &&
                PropertyDigest(ordinary)==PropertyDigest(updated),"CAUSAL_FIXTURE_OLD_PARITY");
            foreach(string k in new string[]{"inputBytes","coveredBytes","cursorBytes","tokens","groups","maxDepth",
                "layoutBytes","textBytes","rawHighBytes","hexEscapes","controlSymbols","unknownControlSymbols",
                "starredGroups","binaryBytes","binaryControls","distinctControls","unknownControls","shapeSha256"})
                Need(System.Object.Equals(baseline[k],current[k]),"CAUSAL_FIXTURE_LEXICAL_PARITY");
            var c=(System.Collections.Generic.Dictionary<string,object>)current["causes"];
            Need(!(bool)c["raw_content_exported"] && (string)c["text_decoding"]=="UNASSESSED" &&
                (string)c["visible_text_equivalence"]=="UNASSESSED" && (string)c["governing_terms"]=="UNASSESSED",
                "CAUSAL_FIXTURE_SCOPE");
            if(i==22)
                Need(Metric(c,"candidate_events")==4 && Metric(c,"visibility_first","HIDDEN_DIRECT")==2 &&
                    Metric(c,"visibility_first_ordinal","HIDDEN_DIRECT")==1 &&
                    Metric(c,"visibility_first","NO_TRACKED_HIDDEN_EVIDENCE")==2 &&
                    Metric(c,"visibility_first_ordinal","NO_TRACKED_HIDDEN_EVIDENCE")==2,
                    "SYNTHETIC_CAUSAL_HIDDEN_RESET");
            else if(i==23)
                Need(Metric(c,"candidate_events")==3 &&
                    Metric(c,"visibility_first","UNRESOLVED_UNKNOWN_CONTROL")==3 &&
                    Metric(c,"visibility_overlap","UNRESOLVED_UNKNOWN_CONTROL")==3 &&
                    Metric(c,"visibility_overlap","UNRESOLVED_UNSUPPORTED_STYLE")==1,
                    "SYNTHETIC_CAUSAL_STYLE_OVERLAP");
            else if(i==24)
                Need(Metric(c,"candidate_events")==3 && Metric(c,"encoding_first","ASSOCIATION_ACTIVE")==2 &&
                    Metric(c,"encoding_first","DEFAULT_DECLARED")==1 && Metric(c,"associated_overlap","HICH")==2 &&
                    Metric(c,"associated_overlap","AF")==2 && Metric(c,"associated_overlap","DBCH")==1,
                    "SYNTHETIC_CAUSAL_ASSOCIATION_RESET");
            else if(i==25)
                Need(Metric(c,"candidate_events")==3 && Metric(c,"visibility_first","UNRESOLVED_SPECIAL")==3 &&
                    Metric(c,"encoding_first","SPECIAL_ACTIVE")==3 && Metric(c,"special_overlap","DELETED")==3 &&
                    Metric(c,"special_overlap","REVISED")==1,"SYNTHETIC_CAUSAL_SPECIAL_STICKY");
            else if(i==26)
                Need(Metric(c,"candidate_events")==4 && Metric(c,"encoding_first","FONT_STATE_UNKNOWN")==3 &&
                    Metric(c,"encoding_first","DIRECT_CHARSET")==1 &&
                    Metric(c,"unknown_font_state_overlap","PARAGRAPH_RESET")==1 &&
                    Metric(c,"unknown_font_state_overlap","STYLE_SELECTION")==1 &&
                    Metric(c,"unknown_font_state_overlap","DIRECT_REF")==1,"SYNTHETIC_CAUSAL_FONT_PROVENANCE");
            else if(i==27)
                Need(Metric(c,"candidate_events")==1 && Metric(c,"encoding_first","FONT_STATE_UNKNOWN")==1 &&
                    Metric(c,"unknown_font_state_overlap","DEFAULT_DECLARATION")==1,
                    "SYNTHETIC_CAUSAL_DEFAULT_DUPLICATE");
            else if(i==28)
                Need(Metric(c,"candidate_events")==1 &&
                    Metric(c,"visibility_first","UNRESOLVED_UNKNOWN_CONTROL")==1 &&
                    Metric(c,"visibility_overlap","UNRESOLVED_SPECIAL")==1 &&
                    Metric(c,"encoding_first","SPECIAL_ACTIVE")==1,"SYNTHETIC_CAUSAL_CROSS_CAUSE");
            hashes.Add(PropertyDigest(c));
        }
        Need(hashes.Count==29,"CAUSAL_FIXTURE_ROSTER");
        return new System.Collections.Generic.Dictionary<string,object>{
            {"causal_fixture_count",29},{"causal_directed_fixtures",7},
            {"causal_fixture_sha256s",hashes.ToArray()},{"actualVendorBytesUsed",false}
        };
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

function Assert-PriorLexicalReceipt($Census) {
    $text=Get-CensusReceiptJson ([ordered]@{census=$Census})
    Assert-CensusPredicate ($text.Length -eq 81154 -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($text))) -ceq
            '2965EF43A87CAA1DCCDA47AF1D4894DA724CC439194EC407AE9D42688502360B')
}

function Assert-PriorPropertyReceipt($Properties) {
    $text=Get-CensusReceiptJson ([ordered]@{properties=$Properties})
    Assert-CensusPredicate ($text.Length -eq 4458 -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
            [Text.Encoding]::UTF8.GetBytes($text))) -ceq
            '77FDC17C618DE0DF62B67A00DB723ECC0B03884CF90705E2663B7792D107BB1E')
}

function Get-ExactLicensePropertyCensus([byte[]]$Body,$Context) {
    $script:PropertyPredicate='EXACT_PRIOR_LEXICAL_CONTEXT'
    Assert-PriorLexicalReceipt $script:Census
    $contextText=Get-CensusReceiptJson ([ordered]@{structuralContext=$Context})
    Assert-CensusPredicate ($contextText.Length -eq 19857 -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
            [Text.Encoding]::UTF8.GetBytes($contextText))) -ceq
            'FF66139870DD5DD8D3901735D1E22F8FBE785D9C647BA6AD1AAAF3C218D12CE2')
    $script:PropertyPredicate='SCAN_HOLD'
    $probe=[FlitzSdkRtfCensus]::ScanProperties($Body,128,300000,512)
    Assert-CensusPredicate ($null -ne $probe -and $probe['accepted'] -eq $true -and
        $probe['extentScope'] -ceq 'COMPLETE_LEXICAL_ONLY' -and $probe.ContainsKey('properties'))
    $properties=$probe['properties']
    Assert-CensusPredicate ($probe.Remove('properties'))
    $script:PropertyPredicate='PROPERTY_LEXICAL_JOIN'
    Assert-PriorLexicalReceipt $probe
    $script:PropertyPredicate='PROPERTY_SCOPE'
    Assert-CensusPredicate ($properties['profile'] -ceq 'BOUNDED_SEMANTIC_PROPERTY_CENSUS_ONLY' -and
        $properties['complete_token_extent'] -eq $true -and $properties['raw_content_exported'] -eq $false -and
        $properties['starred_groups_retained'] -eq 230 -and $properties['unknown_control_names_unassessed'] -eq 218 -and
        $properties['field_instruction_or_label_interpretation'] -ceq 'UNASSESSED' -and
        $properties['text_decoding_and_unicode_fallback'] -ceq 'UNASSESSED' -and
        $properties['visible_text_equivalence'] -ceq 'UNASSESSED' -and
        $properties['governing_terms'] -ceq 'UNASSESSED' -and $properties['successor'] -ceq 'NO')
    $script:PropertyPredicate='PROPERTY_RECEIPT_CAP'
    $text=Get-CensusReceiptJson ([ordered]@{properties=$properties})
    Assert-CensusPredicate ($text.Length -gt 0 -and $text.Length -le 16384)
    $script:PropertyPredicate='EXACT_PRIOR_PROPERTY_RECEIPT'
    Assert-PriorPropertyReceipt $properties
    $script:PropertyPredicate='READY_FOR_HELD_REPEAT'
    return ,$properties
}

function Get-ExactLicensePropertyCauses([byte[]]$Body,$PriorProperties) {
    $script:CausalPredicate='EXACT_PRIOR_PROPERTY_RECEIPT'
    Assert-PriorPropertyReceipt $PriorProperties
    $script:CausalPredicate='SCAN_HOLD'
    $probe=[FlitzSdkRtfCensus]::ScanPropertyCauses($Body,128,300000,512)
    Assert-CensusPredicate ($null -ne $probe -and $probe['accepted'] -eq $true -and
        $probe['extentScope'] -ceq 'COMPLETE_LEXICAL_ONLY' -and
        $probe.ContainsKey('properties') -and $probe.ContainsKey('causes'))
    $properties=$probe['properties']
    $causes=$probe['causes']
    Assert-CensusPredicate ($probe.Remove('properties') -and $probe.Remove('causes'))
    $script:CausalPredicate='EXACT_LEXICAL_PROPERTY_JOIN'
    Assert-PriorLexicalReceipt $probe
    Assert-PriorPropertyReceipt $properties
    Assert-CensusPredicate ((Get-CensusReceiptJson ([ordered]@{properties=$properties})) -ceq
        (Get-CensusReceiptJson ([ordered]@{properties=$PriorProperties})))
    $script:CausalPredicate='CAUSAL_SCOPE'
    $keys=@('profile','candidate_events','role_events','visibility_first','visibility_first_ordinal',
        'visibility_overlap','encoding_first','encoding_first_ordinal','encoding_overlap','associated_overlap',
        'special_overlap','unknown_font_state_overlap','visible_text_equivalence','text_decoding',
        'governing_terms','raw_content_exported','successor')
    Assert-CensusPredicate ($causes.Count -eq $keys.Length)
    foreach($key in $keys){Assert-CensusPredicate ($causes.ContainsKey($key))}
    Assert-CensusPredicate ($causes['profile'] -ceq 'ORIGINAL_CONSERVATIVE_STATE_CAUSES_ONLY' -and
        $causes['candidate_events'] -eq 916 -and
        $causes['candidate_events'] -eq $properties['visibility_properties']['candidate_content_events'] -and
        $causes['candidate_events'] -eq $properties['encoding_properties']['candidate_content_events'] -and
        $causes['raw_content_exported'] -eq $false -and $causes['text_decoding'] -ceq 'UNASSESSED' -and
        $causes['visible_text_equivalence'] -ceq 'UNASSESSED' -and
        $causes['governing_terms'] -ceq 'UNASSESSED' -and $causes['successor'] -ceq 'NO')
    # The original qualified C# observer already checks all first/overlap/role
    # sums, first ordinals and exact old aggregate joins before returning causes.
    $script:CausalPredicate='CAUSAL_RECEIPT_CAP'
    $text=Get-CensusReceiptJson ([ordered]@{causes=$causes})
    Assert-CensusPredicate ($text.Length -gt 0 -and $text.Length -le 8192)
    $script:CausalPredicate='READY_FOR_HELD_REPEAT'
    return ,$causes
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
    $propertyCandidate=$null
    $causalCandidate=$null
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
            $script:Phase = 'installed-license-semantic-property-census'
            $propertyCandidate=Get-ExactLicensePropertyCensus $body $contextCandidate
            $script:Phase = 'installed-license-causal-property-census'
            $causalCandidate=Get-ExactLicensePropertyCauses $body $propertyCandidate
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
        $null -ne $contextCandidate -and $null -ne $propertyCandidate -and $null -ne $causalCandidate)
    $script:ContextObservation=$contextCandidate
    $script:ContextPredicate='OBSERVED'
    $script:PendingProperty=$propertyCandidate
    $script:PropertyPredicate='LICENSE_REPEAT_COMPLETE_PENDING_OTHER_HELD_REPEATS'
    $script:PendingCausal=$causalCandidate
    $script:CausalPredicate='LICENSE_REPEAT_COMPLETE_PENDING_OTHER_HELD_REPEATS'
}
function Open-ExactObservedNotice {
    Assert-ProtectedPath $LicenseDirectory $true
    $name = [IO.Path]::GetFileName($NoticePath)
    Assert-CensusPredicate ($name -ceq 'sdk_third_party_notices.rtf')
    $basename = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData(
        [Text.Encoding]::ASCII.GetBytes($name)))
    Assert-CensusPredicate ($basename -ceq 'C66D2FD0BD2705DC25056705B29D73E83466E9461335A76905D8C5A16C97184C')
    Assert-ProtectedPath $NoticePath $false
    $maximum = 22279
    $file = [IO.FileStream]::new($NoticePath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $mark = Get-HeldStamp $file $maximum
        $digest = Get-HeldHash $file $maximum $mark
        $row = [ordered]@{
            role='VERSION_ROOT/SDK_THIRD_PARTY_NOTICES'; state='EXACT_PATH_PRESENT';
            basenameSha256=$basename; bytes=$file.Length; sha256=$digest; identityRepeated=$false;
            rawExported=$false; contentReview='UNASSESSED'
        }
        $script:Notice=$row
        $script:NoticeHeld=[ordered]@{stream=$file; maximum=$maximum; mark=$mark; row=$row}
        Assert-CensusPredicate ($file.Length -eq $maximum -and $digest -ceq
            'EBB6640A8246B39B70322C5CEC9AAD7A71E86EA7B86C9C604D3A7F3FF1B30E89')
        Assert-PathRepeat $NoticePath $maximum $mark
    } catch { if($null -eq $script:NoticeHeld){$file.Dispose()}; throw }
}
function Confirm-ExactObservedNotice($Held) {
    Assert-CensusPredicate ((Get-HeldHash $Held.stream $Held.maximum $Held.mark) -ceq $Held.row.sha256)
    Assert-PathRepeat $NoticePath $Held.maximum $Held.mark
    $Held.row.identityRepeated=$true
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
        propertyControls=$script:PropertyControls; propertyPredicate=$script:PropertyPredicate;
        propertyCensus=$script:PropertyObservation;
        causalControls=$script:CausalControls; causalPredicate=$script:CausalPredicate;
        causalCensus=$script:CausalObservation;
        exactPriorInstalledPropertyObservation='63fa54f0a8a5123787cf986b71b949ce841e7d46';
        exactPriorCausalPureObservation='7fd2a9fce3b14d17c309a248371ed2ec17aca376';
        exactPriorPropertyPureObservation='4c2caf52f27afd2c22bfb785c0346b115e296a50';
        exactPriorContextObservation='93ce74405b5eab0c9399bab266f8efc3e7484c8c';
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
        $script:Phase='authored-property-controls'
        $script:Role='original-property-controls'
        $script:PropertyControls=[FlitzSdkRtfCensus]::RunPropertyControls()
        Assert-CensusPredicate ($script:PropertyControls['property_census_fixtures'] -eq 22 -and
            $script:PropertyControls['property_bound_refusal'] -eq 1 -and
            !$script:PropertyControls['actualVendorBytesUsed'] -and
            $script:PropertyControls['property_fixture_sha256s'].Length -eq 22)
        # Full canonical dictionaries of exactly the same 22 authored Python golden fixtures.
        $expectedPropertyHashes=@(
            '859dfda379f2d9bca99f797a3beea1403a6f4bbd787bd4172ae045172407854d',
            'e6e35af23a417ee95a084a49bdd7db15e5f704ea47300219a7484cbe315421f5',
            '7e85a5d1599e53aeaf78ca24afd65bc067d93df631c12e2ef1861a7c1a245408',
            '845d16784f9d7618358f3462738d886dc3634e11d4a4a8c906151ae13d9ab26c',
            '89d5576b018a1c4bbb2fdb5f62ee48e8885c70ffffdfcbff891ad8d645dd5bbf',
            'bb27871625bcf69401b258d0a31ad8b6f47f0101b4317c41dca5e2a8d89cebcb',
            '5d9d6a2458b8d77d4a15aa83e14266f8c1f470feb540a1c8a7c1293bb92d18ba',
            '8aae6cef5fb7140c63886eb8657ca325e10932a42efb6ded5d4433e9723e9e05',
            '25bfaf4eabd932fe32aba674d0a1fbbbf17c03f316fcad8f3eb54ae2951a744b',
            '6a2ce022d1aa8a4feccd53d3513e34d5494ecbf6d626b118e50e1356e5b7b70c',
            'e625c7aeb90a84517c29df262476d9490a950f8c10c623b74c05ce6d77ba1d9c',
            'a433429cf4c00d5903b39b8e59be02b37f703c5c92075763a5b5804dc0af486f',
            '0764303ecdc26cad69b03203c18c9de580e66f1ce2bd22cfe53ac4c034588c0e',
            'cd81ac85207341c4408a78ba9ac8f4020084525c814c9e0f318f7fbbb261777c',
            'ef24895f137bf0ad91341bd21d3b6130c63ce039df7af43807da15418a00736e',
            'e23dcf11d11d4cba68a60b538ca0e27040b6057878391cb091a643882358d6fc',
            '20cf80f13a9696cecd93c444272cc650bcf6ec6ec6bf73b86f68a03814001fc8',
            '084f3459f3fa4962e94b297f7ad20d70cfc8422897f5b8e3a5a6326be81b3e97',
            'b22d884b424e9d2d5d48096c7dd4b3afcd94040f5a3be3992005a320a8a0ece4',
            '22a2962a65edee48663e5937794df507a4dd1d9c54a8417b86fea4a5a5ad278d',
            '62563f1bd719347db5536e87e15e0e8ec28f953758c86ec2e5218d9f5eeaa74d',
            'ba12f1ca5080aaaa78cac7002036fc7fb88c54ce3fdcdf19ec0a33b9543e937e'
        )
        for($i=0;$i -lt $expectedPropertyHashes.Length;$i++){
            Assert-CensusPredicate ($script:PropertyControls['property_fixture_sha256s'][$i] -ceq
                $expectedPropertyHashes[$i])
        }
        $script:Phase='authored-property-causal-controls'
        $script:Role='original-causal-property-controls'
        $script:CausalControls=[FlitzSdkRtfCensus]::RunCausalControls()
        Assert-CensusPredicate ($script:CausalControls['causal_fixture_count'] -eq 29 -and
            $script:CausalControls['causal_directed_fixtures'] -eq 7 -and
            !$script:CausalControls['actualVendorBytesUsed'] -and
            $script:CausalControls['causal_fixture_sha256s'].Length -eq 29)
        # Exact ordered genuine Python R1 full causal dictionaries. Equal
        # digests are permitted when distinct fixtures have identical causes.
        $expectedCausalHashes=@(
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            '3ea60806ef882e899ca3c98a931d7ee690f20fbee9916e34f26211eec20ae347',
            'cfb7eed1295828168bb3e6abc375d094d3a5656a9a9a4915692558bc392ed023',
            '92760bc9e402eea990de367ab79f0fba99f26108d7169a1b75e1a8bea781248f',
            '4dc924fde6848809c1798ed82ca1cd9c34d4408898fd49e7b615611f45591f88',
            'c0cfa436db30d483e6801ca3469b68b10bba8b029138829701b1f3418153f318',
            'edb6a129bbcb4b29df3029e14376122248e76b3042d896a0d2b7af427f7d508e',
            'edb6a129bbcb4b29df3029e14376122248e76b3042d896a0d2b7af427f7d508e',
            '8ae3fe8d948571b36a19329b9e794b3aca7b446d76d7aafeea92f08a3c27edc9',
            '98b155798eeb8ab169cf1ad0aa7163cd8d7315d57fcc45afb965a4b4d775f9ee',
            'cc49334624ca033249f7d8f07b18b117bea4c382936a8fdf70a430e93b405891',
            '07831bd60b20f97b4127002d5420d40cb5472b136838a1f2c2ae78f1509ac1d7',
            '8ae3fe8d948571b36a19329b9e794b3aca7b446d76d7aafeea92f08a3c27edc9',
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            '8ae3fe8d948571b36a19329b9e794b3aca7b446d76d7aafeea92f08a3c27edc9',
            'b02a88518a773f8d701be9c44825a71c98c03783ab20749b123479161e8e614d',
            '74b8e0a7e796ce9fd7ac91d6493c06ea58ca6e0a4a0bd508b9b833552aade983',
            'b02a88518a773f8d701be9c44825a71c98c03783ab20749b123479161e8e614d',
            'f7bcae5d119862e0a77e13639f4be0a3e78fdce57da08d31b24e17212bd55807',
            'c0cfa436db30d483e6801ca3469b68b10bba8b029138829701b1f3418153f318',
            '364dfd1ecddca4feebda2886755c78d59a3164de2bb86e87687e7e57444246da',
            '1b270953e60c51b369dc4b24a3fa86dd87a95771587b47e25d907e246608edc6',
            '12725211a6a06979b611472bfafa2f9af3756e3f5349d9e731297b5149d432af',
            'd2f441cff50fe950b9025b066f7308e7919628d8ca33379d50daa78b301ea211',
            'd2c44d9686fe0728350e16fe63d0cbf79fe61615a12bc16246d57b540f6c5160',
            '15c16800d4060d0d2652ffe0217e3f929c9ae67395795ce3ec85f977c26f88c7'
        )
        for($i=0;$i -lt $expectedCausalHashes.Length;$i++){
            Assert-CensusPredicate ($script:CausalControls['causal_fixture_sha256s'][$i] -ceq
                $expectedCausalHashes[$i])
        }
        $script:Phase = 'sdk-registry'
        $script:Role = 'sdk-26100-bundle'
        $script:Bundle = Get-SdkRegistry
        Confirm-ExactSdkBundle $script:Bundle
        $script:Phase = 'exact-prior-stock-tool-identity'
        $script:Role = 'makeappx-x64'
        Open-ObservedMakeAppxIdentity
        $script:Phase = 'exact-prior-notice-admission'
        $script:Role = 'VERSION_ROOT/SDK_THIRD_PARTY_NOTICES'
        Open-ExactObservedNotice
        $script:Phase = 'installed-license-admission'
        $script:Role = 'VERSION_ROOT/SDK_LICENSE'
        Assert-ProtectedPath $LicenseDirectory $true
        Invoke-InstalledLicenseCensus
        $script:Phase = 'held-repeat'
        $script:Role = 'none'
    } finally {
        if ($null -ne $script:NoticeHeld) {
            try { Confirm-ExactObservedNotice $script:NoticeHeld }
            catch { $script:PostFailures.Add('NOTICE_REPEAT_HOLD') }
            finally { $script:NoticeHeld.stream.Dispose() }
        }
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
        $null -ne $script:ContextObservation -and $script:ContextControls['accepted'] -eq $true -and
        $script:PropertyControls['property_census_fixtures'] -eq 22 -and
        $script:CausalControls['causal_fixture_count'] -eq 29 -and
        $null -ne $script:PendingProperty -and $script:PropertyPredicate -ceq
            'LICENSE_REPEAT_COMPLETE_PENDING_OTHER_HELD_REPEATS' -and
        $null -ne $script:PendingCausal -and $script:CausalPredicate -ceq
            'LICENSE_REPEAT_COMPLETE_PENDING_OTHER_HELD_REPEATS')
    $script:PropertyObservation=$script:PendingProperty
    $script:PendingProperty=$null
    $script:PropertyPredicate='OBSERVED_COMPLETE_PROPERTY_STRUCTURE_ONLY'
    $script:CausalObservation=$script:PendingCausal
    $script:PendingCausal=$null
    $script:CausalPredicate='OBSERVED_COMPLETE_CAUSAL_STRUCTURE_ONLY'
    $script:Phase = 'review-required'
    $script:Role = 'none'
    Write-Receipt 'INERT_PROPERTY_CAUSAL_CENSUS_OBSERVED_TERMS_UNASSESSED' 0
} catch {
    # Only closed phase/role/predicate/receipt fields; no raw exception or path.
    Write-Receipt 'HOLD' 78
}
