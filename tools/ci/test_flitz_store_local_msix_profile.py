"""Synthetic exact local desktop/CFAPI profile controls; no real package."""

import unittest
from dataclasses import replace
from hashlib import sha256

import flitz_store_local_msix_profile as profile


def pin(body):
    return profile.Pin(len(body), sha256(body).hexdigest())


def context(
    product=profile.Product.FS,
    architecture=profile.Architecture.X64,
    intent=profile.Intent.RETAIL_SHAPED_SOURCE,
    local_profile=profile.LocalProfile.CFAPI_LOCAL_PROJECTION,
):
    return profile.Context(product, architecture, intent, local_profile)


def fixture(ctx):
    """Independent literal authored subset, no call into production builder."""
    product = ctx.product.value
    private = ctx.intent is profile.Intent.PRIVATE_UNSIGNED_SHAPED_SOURCE
    marker = "PrivateFixture" if private else "RetailFixture"
    name = product + "." + marker
    display = product + " " + marker
    publisher = (
        "CN=Flitz Synthetic Private Profile, OID.2.25.311729368913984317654407730594956997722=1"
        if private
        else "CN=Flitz Synthetic Retail Profile"
    )
    exe = "bin\\" + product + "Fixture.exe"
    shell = ctx.local_profile is profile.LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE
    handler_ns = ""
    handler = ""
    if shell:
        handler_ns = (
            '\n xmlns:desktop3="http://schemas.microsoft.com/appx/manifest/desktop/windows10/3"'
            '\n xmlns:com="http://schemas.microsoft.com/appx/manifest/com/windows10"'
        )
        handler = rf'''
<Extensions>
 <desktop3:Extension Category="windows.cloudFiles">
  <desktop3:CloudFiles>
   <desktop3:CustomStateHandler Clsid="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/>
  </desktop3:CloudFiles>
 </desktop3:Extension>
 <com:Extension Category="windows.comServer">
  <com:ComServer>
   <com:ExeServer Executable="{exe}" DisplayName="{display}">
    <com:Class Id="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/>
   </com:ExeServer>
  </com:ComServer>
 </com:Extension>
</Extensions>'''
    package = (
        rf'''<?xml version="1.0" encoding="UTF-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
 xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
 xmlns:uap10="http://schemas.microsoft.com/appx/manifest/uap/windows10/10"
 xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"{handler_ns}
 IgnorableNamespaces="uap uap10 rescap">
 <Identity Name="{name}" Publisher="{publisher}" Version="1.0.0.0" ProcessorArchitecture="{ctx.architecture.value}"/>
 <Properties>
  <DisplayName>{display}</DisplayName>
  <PublisherDisplayName>Synthetic Fixture</PublisherDisplayName>
  <Description>Original local-only desktop profile fixture</Description>
  <Logo>resources\brand\msix\StoreLogo.png</Logo>
 </Properties>
 <Resources><Resource Language="en-us"/></Resources>
 <Dependencies><TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.22000.0"'''
        rf''' MaxVersionTested="10.0.26100.0"/></Dependencies>
 <Capabilities><rescap:Capability Name="runFullTrust"/></Capabilities>
 <Applications>
  <Application Id="{product}Fixture" Executable="{exe}"'''
        rf''' uap10:RuntimeBehavior="packagedClassicApp" uap10:TrustLevel="mediumIL">
   <uap:VisualElements DisplayName="{display}" Description="Original local-only desktop'''
        rf''' profile fixture" BackgroundColor="transparent"
    Square150x150Logo="resources\brand\msix\Square150x150Logo.png"'''
        rf""" Square44x44Logo="resources\brand\msix\Square44x44Logo.png"/>
{handler}
  </Application>
 </Applications>
</Package>
"""
    ).encode("ascii")
    arch = "amd64" if ctx.architecture is profile.Architecture.X64 else "arm64"
    executable = (
        rf'''<?xml version="1.0" encoding="UTF-8"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
 <assemblyIdentity type="win32" name="{name}" version="1.0.0.0" processorArchitecture="{arch}"/>
 <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
  <security><requestedPrivileges><requestedExecutionLevel level="asInvoker"'''
        rf""" uiAccess="false"/></requestedPrivileges></security>
 </trustInfo>
</assembly>
"""
    ).encode("ascii")
    roster = (
        profile.PayloadRole("APPLICATION_EXE", exe, pin(b"fixture-exe")),
        profile.PayloadRole("STORE_LOGO", r"resources\brand\msix\StoreLogo.png", pin(b"fixture-store")),
        profile.PayloadRole("SQUARE_150_LOGO", r"resources\brand\msix\Square150x150Logo.png", pin(b"fixture-150")),
        profile.PayloadRole("SQUARE_44_LOGO", r"resources\brand\msix\Square44x44Logo.png", pin(b"fixture-44")),
    )
    return package, executable, roster


def mutation(raw, old, new):
    assert raw.count(old) == 1
    return raw.replace(old, new)


class LocalMsixSourceProfileTests(unittest.TestCase):
    def observe(self, ctx=None, package=None, embedded=None, roster=None, package_pin=None, embedded_pin=None):
        ctx = context() if ctx is None else ctx
        a, b, c = fixture(ctx)
        a = a if package is None else package
        b = b if embedded is None else embedded
        c = c if roster is None else roster
        return profile.observe(
            ctx,
            a,
            pin(a) if package_pin is None else package_pin,
            b,
            pin(b) if embedded_pin is None else embedded_pin,
            c,
        )

    def rejected(self, ctx, raw, embedded=False):
        with self.assertRaises(profile.StoreHold):
            if embedded:
                self.observe(ctx=ctx, embedded=raw)
            else:
                self.observe(ctx=ctx, package=raw)

    def test_exact_context_matrix_and_false_authorities(self):
        positive = 0
        for product in profile.Product:
            scopes = (
                (profile.LocalProfile.CFAPI_LOCAL_PROJECTION, profile.LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE)
                if product is profile.Product.FS
                else (profile.LocalProfile.ORDINARY_DESKTOP,)
            )
            for arch in profile.Architecture:
                for intent in profile.Intent:
                    for scope in scopes:
                        ctx = context(product, arch, intent, scope)
                        with self.subTest(ctx=ctx):
                            a, b, _ = fixture(ctx)
                            result = self.observe(ctx)
                            self.assertEqual(result.state, "SOURCE_PROFILE_RELATION")
                            self.assertEqual(result.context, ctx)
                            self.assertEqual(result.package_manifest_sha256, pin(a).sha256)
                            self.assertEqual(result.executable_manifest_sha256, pin(b).sha256)
                            self.assertEqual(result.payload_role_count, 4)
                            self.assertEqual(result.payload_declared_bytes, 45)
                            self.assertEqual(
                                result.handler_count, int(scope is profile.LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE)
                            )
                            self.assertEqual(result.declared_capabilities, ("runFullTrust",))
                            self.assertEqual(result.declared_package_dependency_count, 0)
                            self.assertTrue(result.full_trust_review_required)
                            self.assertTrue(result.no_mandatory_internet_capability_in_profile)
                            for key in (
                                "declared_internet_capability",
                                "declared_elevation_capability",
                                "declared_service_or_driver_registration",
                                "package_identity_real",
                                "independent_volume",
                                "actual_no_fee_authority",
                                "package_built",
                                "wack_run",
                                "install_authorized",
                                "trust_change_authorized",
                                "submission_authorized",
                                "successor_authorized",
                            ):
                                self.assertIs(getattr(result, key), False)
                            for key in (
                                "external_dependency_rights",
                                "network_behavior",
                                "backend_runtime",
                                "shell_handler_runtime",
                                "certification",
                            ):
                                self.assertEqual(getattr(result, key), "UNASSESSED")
                            self.assertEqual(result.actual_payload_native_join, "EXTERNAL_PRECONDITION")
                            self.assertEqual(
                                result.fee_path, "STORE_MSIX_RE_SIGN_AFTER_CERTIFICATION_SEPARATE_OWNER_ACCOUNT_TITLE"
                            )
                            self.assertEqual(
                                result.makeappx_plan, "DEFAULT_SEMANTIC_VALIDATION_THEN_INDEPENDENT_READBACK"
                            )
                            self.assertEqual(
                                result.wack_plan, "UNINSTALLED_APPXPACKAGEPATH_SEPARATE_ACTIVE_USER_ADMIN_AUTHORITY"
                            )
                            self.assertEqual(result.deployment_plan, "EXPLICIT_SEPARATE_AUTHORITY_NO_TRUST_BYPASS")
                            positive += 1
        self.assertEqual(positive, 16)

    def test_payload_roster_independent_kat(self):
        result = self.observe()
        self.assertEqual(
            result.payload_roster_sha256, "345bcdb4b9ff456c0c11cecffd31e88b7d438407869acddc8928c4da965743b3"
        )

    def test_context_closed_types_and_product_scope(self):
        c = context()
        package, exe, roster = fixture(c)
        cases = (
            None,
            {},
            replace(c, product="FlitzFS"),
            replace(c, architecture="x64"),
            replace(c, intent="RETAIL_SHAPED_SOURCE"),
            replace(c, local_profile="CFAPI_LOCAL_PROJECTION"),
            replace(c, local_profile=profile.LocalProfile.ORDINARY_DESKTOP),
            replace(c, product=profile.Product.ZIP),
            replace(c, product=profile.Product.RAM),
        )
        for bad in cases:
            with self.subTest(bad=bad), self.assertRaises(profile.StoreHold):
                profile.observe(bad, package, pin(package), exe, pin(exe), roster)

    def test_raw_pin_shapes_and_mismatch(self):
        c = context()
        a, b, _ = fixture(c)
        for value in (
            None,
            True,
            {},
            profile.Pin(True, pin(a).sha256),
            profile.Pin(0, pin(a).sha256),
            profile.Pin(len(a) + 1, pin(a).sha256),
            profile.Pin(len(a), "0" * 64),
            profile.Pin(len(a), pin(a).sha256.upper()),
            profile.Pin(len(a), "1" * 64),
        ):
            # None would mean default in the convenience observe; call API directly.
            with self.subTest(value=value), self.assertRaises(profile.StoreHold):
                profile.package_relation(a, value, c)
        for value in (profile.Pin(len(b), "2" * 64), profile.Pin(1, pin(b).sha256), profile.Pin(8193, pin(b).sha256)):
            with self.subTest(value=value), self.assertRaises(profile.StoreHold):
                profile.executable_relation(b, value, c)
        with self.assertRaises(profile.StoreHold):
            profile.package_relation(bytearray(a), pin(a), c)

    def test_raw_xml_privacy_and_extent(self):
        c = context()
        a, _b, _ = fixture(c)
        cases = (
            b"\xef\xbb\xbf" + a,
            a.replace(b"\n", b"\r\n"),
            a[:-1],
            a[:-1] + b" \n",
            a.replace(b"Synthetic Fixture", b"Synthetic &amp; Fixture"),
            b"<!DOCTYPE Package [<!ENTITY x SYSTEM 'file:///does-not-exist'>]>\n" + a,
            a.replace(b"<Properties>", b"<!-- ignored --><Properties>"),
            a.replace(b"<Properties>", b"<![CDATA[ignore]]><Properties>"),
            a.replace(b"<Properties>", b"<?probe test?><Properties>"),
            a.replace(b"Synthetic Fixture", b"Synthetic\x00Fixture"),
            a.replace(b"Synthetic Fixture", b"Synthetic\xffFixture"),
            a.replace(b"<Properties>", b"<Properties>" + b" " * 24576),
        )
        for raw in cases:
            with self.subTest(size=len(raw)):
                self.rejected(c, raw)

    def test_lexical_namespace_and_ignored_extension_refusals(self):
        c = context()
        a, _b, _ = fixture(c)
        cases = (
            a.replace(b" xmlns:uap=", b" xmlns:other=").replace(b"uap:", b"other:"),
            a.replace(b'IgnorableNamespaces="uap uap10 rescap"', b'IgnorableNamespaces="uap10 rescap uap"'),
            a.replace(b" xmlns:uap=", b' xmlns:bad="urn:bad" xmlns:uap='),
            a.replace(b"<Properties>", b'<Properties xmlns="urn:unknown">'),
            a.replace(
                b"<Properties>", b'<Properties xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10">'
            ),
            a.replace(b"</Package>", b"<uap:Unknown/></Package>"),
            a.replace(b"<Capabilities>", b"<Capabilities>not-allowed"),
            a.replace(b"<Applications>", b"<Applications><Unknown/>"),
        )
        for raw in cases:
            self.rejected(c, raw)

    def test_synthetic_identity_and_unsigned_marker_boundary(self):
        rctx = context()
        pctx = replace(rctx, intent=profile.Intent.PRIVATE_UNSIGNED_SHAPED_SOURCE)
        retail, rexe, _ = fixture(rctx)
        private, pexe, _ = fixture(pctx)
        self.assertNotEqual(pin(retail), pin(private))
        self.assertNotEqual(pin(rexe), pin(pexe))
        for c, a in ((rctx, private), (pctx, retail)):
            self.rejected(c, a)
        for c, raw, old, new in (
            (rctx, retail, b"FlitzFS.RetailFixture", b"RealProduct"),
            (rctx, retail, b"CN=Flitz Synthetic Retail Profile", b"CN=Microsoft Corporation"),
            (rctx, retail, b'Version="1.0.0.0"', b'Version="2.0.0.0"'),
            (pctx, private, b", OID.2.25.311729368913984317654407730594956997722=1", b""),
            (
                pctx,
                private,
                b"CN=Flitz Synthetic Private Profile, OID.2.25.311729368913984317654407730594956997722=1",
                b"OID.2.25.311729368913984317654407730594956997722=1, CN=Flitz Synthetic Private Profile",
            ),
        ):
            self.rejected(c, mutation(raw, old, new))
        self.rejected(rctx, pexe, embedded=True)
        self.rejected(pctx, rexe, embedded=True)

    def test_local_mediumil_no_elevation_network_service_or_driver(self):
        c = context()
        a, _b, _ = fixture(c)
        cases = (
            (b'Name="runFullTrust"', b'Name="allowElevation"'),
            (b'Name="runFullTrust"', b'Name="internetClient"'),
            (b"</Capabilities>", b'<Capability Name="internetClient"/></Capabilities>'),
            (b"</Capabilities>", b'<Capability Name="privateNetworkClientServer"/></Capabilities>'),
            (b"</Capabilities>", b'<rescap:Capability Name="allowElevation"/></Capabilities>'),
            (b"</Capabilities>", b'<rescap:Capability Name="runFullTrust"/></Capabilities>'),
            (b'<rescap:Capability Name="runFullTrust"/>', b""),
            (b'uap10:RuntimeBehavior="packagedClassicApp"', b'uap10:RuntimeBehavior="win32App"'),
            (b'uap10:TrustLevel="mediumIL"', b'uap10:TrustLevel="appContainer"'),
            (b'uap10:TrustLevel="mediumIL"', b'EntryPoint="Windows.FullTrustApplication"'),
            (b"</Application>", b'<Extensions><Extension Category="windows.service"/></Extensions></Application>'),
            (b"</Application>", b'<Extensions><Extension Category="windows.driver"/></Extensions></Application>'),
            (b"</Package>", b'<Extensions><Extension Category="windows.service"/></Extensions></Package>'),
        )
        for old, new in cases:
            self.rejected(c, mutation(a, old, new))

    def test_fixed_desktop_family_dependency_and_arch(self):
        c = context()
        a, _b, _ = fixture(c)
        for old, new in (
            (b'Name="Windows.Desktop"', b'Name="Windows.Universal"'),
            (b'MinVersion="10.0.22000.0"', b'MinVersion="10.0.19041.0"'),
            (b'MaxVersionTested="10.0.26100.0"', b'MaxVersionTested="10.0.26300.0"'),
            (b'ProcessorArchitecture="x64"', b'ProcessorArchitecture="neutral"'),
            (b"</Dependencies>", b'<PackageDependency Name="Extra" MinVersion="1.0.0.0"/></Dependencies>'),
            (b"</Applications>", b'<Application Id="Other"/></Applications>'),
        ):
            self.rejected(c, mutation(a, old, new))
        self.rejected(replace(c, architecture=profile.Architecture.ARM64), a)

    def test_closed_visual_and_executable_references(self):
        c = context()
        a, _b, _ = fixture(c)
        for old, new in (
            (b'Executable="bin\\FlitzFSFixture.exe"', b'Executable="C:\\FlitzFSFixture.exe"'),
            (b'Executable="bin\\FlitzFSFixture.exe"', b'Executable="bin\\..\\FlitzFSFixture.exe"'),
            (b'Executable="bin\\FlitzFSFixture.exe"', b'Executable="bin\\CON.exe"'),
            (b"<Logo>resources\\brand\\msix\\StoreLogo.png</Logo>", b"<Logo>other.png</Logo>"),
            (b'Square44x44Logo="resources\\brand\\msix\\Square44x44Logo.png"', b'Square44x44Logo="elsewhere.png"'),
            (b'BackgroundColor="transparent"', b'BackgroundColor="white"'),
            (b'Language="en-us"', b'Language="en"'),
        ):
            self.rejected(c, mutation(a, old, new))

    def test_closed_cfapi_shell_handler_and_com_join(self):
        c = context(local_profile=profile.LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE)
        a, _b, _ = fixture(c)
        for old, new in (
            (b'Category="windows.cloudFiles"', b'Category="windows.service"'),
            (b'Category="windows.comServer"', b'Category="windows.cloudFiles"'),
            (
                b'<desktop3:CustomStateHandler Clsid="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/>',
                b'<desktop3:CustomStateHandler Clsid="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf512"/>',
            ),
            (
                b'<com:Class Id="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/>',
                b'<com:Class Id="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf512"/>',
            ),
            (b'<com:ExeServer Executable="bin\\FlitzFSFixture.exe"', b'<com:ExeServer Executable="bin\\Other.exe"'),
            (
                b'<com:ExeServer Executable="bin\\FlitzFSFixture.exe"',
                b'<com:ExeServer Arguments="/other" Executable="bin\\FlitzFSFixture.exe"',
            ),
            (
                b'<com:ExeServer Executable="bin\\FlitzFSFixture.exe"',
                b'<com:ExeServer LaunchAndActivationPermission="D:(A;;GA;;;WD)" Executable="bin\\FlitzFSFixture.exe"',
            ),
            (b"</com:ExeServer>", b'<com:Class Id="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/></com:ExeServer>'),
            (b'<desktop3:CustomStateHandler Clsid="4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"/>', b""),
        ):
            self.rejected(c, mutation(a, old, new))
        self.rejected(context(), a)
        self.rejected(c, fixture(context())[0])

    def test_executable_manifest_as_invoker_exact(self):
        c = context()
        _a, b, _ = fixture(c)
        for old, new in (
            (b'level="asInvoker"', b'level="requireAdministrator"'),
            (b'level="asInvoker"', b'level="highestAvailable"'),
            (b'uiAccess="false"', b'uiAccess="true"'),
            (b'processorArchitecture="amd64"', b'processorArchitecture="arm64"'),
            (b'name="FlitzFS.RetailFixture"', b'name="Another.App"'),
            (b'manifestVersion="1.0"', b'manifestVersion="2.0"'),
            (b'xmlns="urn:schemas-microsoft-com:asm.v3"', b'xmlns="urn:schemas-microsoft-com:asm.v2"'),
            (b"</assembly>", b"<autoElevate>true</autoElevate></assembly>"),
            (
                b"</requestedPrivileges>",
                b'<requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges>',
            ),
            (b'<requestedExecutionLevel level="asInvoker" uiAccess="false"/>', b""),
            (b"</assembly>", b"<dependency/></assembly>"),
        ):
            self.rejected(c, mutation(b, old, new), embedded=True)

    def test_payload_roster_no_hidden_or_foreign_executable(self):
        c = context()
        _a, _b, r = fixture(c)
        for bad in (
            [],
            r[:-1],
            r + (r[0],),
            tuple(reversed(r)),
            (replace(r[0], path="bin\\Other.exe"),) + r[1:],
            (replace(r[0], role="DRIVER"),) + r[1:],
            (replace(r[0], path="bin\\FlitzFSFixture.sys"),) + r[1:],
            (replace(r[0], path="bin/FlitzFSFixture.exe"),) + r[1:],
            (replace(r[0], path="bin\\flitzfsfixture.exe"),) + r[1:],
            (replace(r[0], role=True),) + r[1:],
            ({"role": "APPLICATION_EXE"},) + r[1:],
        ):
            with self.subTest(bad=bad), self.assertRaises(profile.StoreHold):
                self.observe(c, roster=bad)

    def test_payload_pin_and_total_failure(self):
        c = context()
        _a, _b, r = fixture(c)
        original = r[0]
        for p in (
            None,
            profile.Pin(True, original.pin.sha256),
            profile.Pin(0, original.pin.sha256),
            profile.Pin(64 * 1024 * 1024 + 1, original.pin.sha256),
            profile.Pin(1, "0" * 64),
            profile.Pin(1, original.pin.sha256.upper()),
        ):
            with self.assertRaises(profile.StoreHold):
                self.observe(c, roster=(replace(original, pin=p),) + r[1:])
        huge = tuple(replace(x, pin=profile.Pin(64 * 1024 * 1024, x.pin.sha256)) for x in r)
        with self.assertRaises(profile.StoreHold):
            self.observe(c, roster=huge)
        # External role metadata changing validly changes the relation digest;
        # it is not an authenticity or actual-byte proof.
        changed = (replace(original, pin=profile.Pin(1, "1" * 64)),) + r[1:]
        observed = self.observe(c, roster=changed)
        self.assertNotEqual(observed.payload_roster_sha256, self.observe(c).payload_roster_sha256)
        self.assertEqual(observed.payload_declared_bytes, 35)
        self.assertEqual(observed.actual_payload_native_join, "EXTERNAL_PRECONDITION")


if __name__ == "__main__":
    unittest.main()
